#include "udf.h"
#include "dpm.h"
#include <math.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Sand injection parameters */
#define V_SAND                  5.0
#define X_MIN                   0.0
#define X_MAX                   1.0
#define Z_MIN                   0.0
#define Z_MAX                   1.0
#define LAMBDA                  30.0

/* Face UDM indices */
#define UDM_M_CYCLE             0
#define UDM_M_TOTAL             1
#define UDM_DELTA_H             2
#define UDM_BED_HEIGHT          3
#define UDM_BED_HEIGHT_INITIAL  4

/* Cell UDM indices for post-processing */
#define UDM_BED_HEIGHT_VIS      5
#define UDM_M_TOTAL_VIS         6

/* Morphology parameters */
#define SAND_BED_ZONE_ID        28
#define INITIAL_BED_HEIGHT      0.0
#define RHO_B                   1600.0
#define MORPH_DT                0.1
#define H_MAX                   0.10
#define REPOSE_ANGLE_DEG        32.0
#define TRANSFER_COEF           1.0

/* Increase MAX_FACES if a single parallel partition contains more faces. */
#define MAX_FACES               100000
#define MAX_NEIGHBORS           8

static face_t face_list[MAX_FACES];
static int face_count = 0;
static int neighbor_count[MAX_FACES];
static int neighbor_index[MAX_FACES][MAX_NEIGHBORS];
static real neighbor_dist[MAX_FACES][MAX_NEIGHBORS];
static real bed_h_buf[MAX_FACES];
static real delta_h_buf[MAX_FACES];
static real delta_h_in_buf[MAX_FACES];
static real delta_h_out_buf[MAX_FACES];
static int neighbors_built = 0;
static real last_morph_time = -1.0;

static real uniform_random_number(void)
{
    real r = (real)rand() / (real)RAND_MAX;

    if (r <= 1.0e-6)
        r = 1.0e-6;
    else if (r >= 1.0 - 1.0e-6)
        r = 1.0 - 1.0e-6;

    return r;
}

static real exponential_random_number(void)
{
    real r = uniform_random_number();
    real h = Z_MAX - Z_MIN;

    return Z_MIN - log(1.0 - r * (1.0 - exp(-LAMBDA * h))) / LAMBDA;
}

static Thread *get_sand_bed_thread(Domain *domain)
{
    Thread *t = Lookup_Thread(domain, SAND_BED_ZONE_ID);

    if (t == NULL)
        Message0("ERROR: sand_bed zone %d was not found.\n", SAND_BED_ZONE_ID);

    return t;
}

static void reset_redistribution_cache(void)
{
    face_count = 0;
    neighbors_built = 0;
    last_morph_time = -1.0;
}

static int build_neighbors(Thread *t)
{
    face_t f;
    face_t g;
    Node *vf;
    Node *vg;
    real xf[ND_ND];
    real xg[ND_ND];
    real dx[ND_ND];
    int i, j, k, n, m;
    int share_node;

    if (neighbors_built)
        return 1;

    face_count = 0;
    begin_f_loop(f, t)
    {
        if (face_count >= MAX_FACES)
        {
            Message0("ERROR: MAX_FACES (%d) is too small for sand_bed zone %d.\n",
                     MAX_FACES, SAND_BED_ZONE_ID);
            return 0;
        }

        face_list[face_count] = f;
        neighbor_count[face_count] = 0;
        face_count++;
    }
    end_f_loop(f, t)

    for (i = 0; i < face_count; ++i)
    {
        f = face_list[i];
        F_CENTROID(xf, f, t);

        for (j = 0; j < face_count; ++j)
        {
            if (i == j)
                continue;

            g = face_list[j];
            share_node = 0;

            f_node_loop(f, t, n)
            {
                vf = F_NODE(f, t, n);
                f_node_loop(g, t, m)
                {
                    vg = F_NODE(g, t, m);
                    if (vf == vg)
                    {
                        share_node = 1;
                        break;
                    }
                }
                if (share_node)
                    break;
            }

            if (!share_node || neighbor_count[i] >= MAX_NEIGHBORS)
                continue;

            F_CENTROID(xg, g, t);
            NV_VV(dx, =, xf, -, xg);
            neighbor_index[i][neighbor_count[i]] = j;
            neighbor_dist[i][neighbor_count[i]] = NV_MAG(dx);
            neighbor_count[i]++;
        }
    }

    neighbors_built = 1;
    return 1;
}

static void sync_final_bed_height_to_cells(Thread *face_thread)
{
    face_t f;
    cell_t c0;
    Thread *cell_thread;

    begin_f_loop(f, face_thread)
    {
        c0 = F_C0(f, face_thread);
        cell_thread = F_C0_THREAD(f, face_thread);

        if (cell_thread != NULL)
        {
            C_UDMI(c0, cell_thread, UDM_BED_HEIGHT_VIS) =
                F_UDMI(f, face_thread, UDM_BED_HEIGHT);
            C_UDMI(c0, cell_thread, UDM_M_TOTAL_VIS) =
                F_UDMI(f, face_thread, UDM_M_TOTAL);
        }
    }
    end_f_loop(f, face_thread)
}

DEFINE_DPM_INJECTION_INIT(natural_sand_exponential, I)
{
    Particle *p;

    loop(p, I->p)
    {
        P_POS(p)[0] = X_MIN + (X_MAX - X_MIN) * uniform_random_number();
        P_POS(p)[1] = 0.0;
        P_POS(p)[2] = exponential_random_number();

        P_VEL(p)[0] = 0.0;
        P_VEL(p)[1] = V_SAND;
        P_VEL(p)[2] = 0.0;
    }
}

DEFINE_DPM_BC(sand_bed_deposition, p, t, f, f_normal, dim)
{
    real mp = P_MASS(p);

    if (mp > 0.0)
    {
        F_UDMI(f, t, UDM_M_CYCLE) += mp;
        F_UDMI(f, t, UDM_M_TOTAL) += mp;
    }

    return PATH_ABORT;
}

DEFINE_INIT(initialize_sand_bed, domain)
{
    Thread *t = get_sand_bed_thread(domain);
    face_t f;

    if (t == NULL)
        return;

#if !RP_HOST
    begin_f_loop(f, t)
    {
        F_UDMI(f, t, UDM_M_CYCLE) = 0.0;
        F_UDMI(f, t, UDM_M_TOTAL) = 0.0;
        F_UDMI(f, t, UDM_DELTA_H) = 0.0;
        F_UDMI(f, t, UDM_BED_HEIGHT) = INITIAL_BED_HEIGHT;
        F_UDMI(f, t, UDM_BED_HEIGHT_INITIAL) = INITIAL_BED_HEIGHT;
    }
    end_f_loop(f, t)

    reset_redistribution_cache();
    sync_final_bed_height_to_cells(t);
#endif
}

DEFINE_EXECUTE_AT_END(update_sand_bed)
{
    Domain *domain;
    Thread *t;
    face_t f;
    real current_time = RP_Get_Real("flow-time");

    if (current_time - last_morph_time < MORPH_DT - 1.0e-9)
        return;

    domain = Get_Domain(1);
    t = get_sand_bed_thread(domain);
    if (t == NULL)
        return;

#if !RP_HOST
    {
        real A[ND_ND];
        real area;
        real m_cycle;
        real delta_h;
        real tan_theta = tan(REPOSE_ANGLE_DEG * M_PI / 180.0);
        int i, j, k;

        /* Step 1: convert newly trapped mass to bed-height increment. */
        begin_f_loop(f, t)
        {
            m_cycle = F_UDMI(f, t, UDM_M_CYCLE);
            F_AREA(A, f, t);
            area = NV_MAG(A);
            delta_h = (area > 1.0e-20) ? m_cycle / (RHO_B * area) : 0.0;

            F_UDMI(f, t, UDM_DELTA_H) = delta_h;
            F_UDMI(f, t, UDM_BED_HEIGHT) += delta_h;
            F_UDMI(f, t, UDM_M_CYCLE) = 0.0;
        }
        end_f_loop(f, t)

        /* Step 2: redistribute excess height using the angle-of-repose rule. */
        if (build_neighbors(t))
        {
            for (i = 0; i < face_count; ++i)
            {
                f = face_list[i];
                bed_h_buf[i] = F_UDMI(f, t, UDM_BED_HEIGHT);
                delta_h_buf[i] = F_UDMI(f, t, UDM_DELTA_H);
                delta_h_in_buf[i] = 0.0;
                delta_h_out_buf[i] = 0.0;
            }

            for (i = 0; i < face_count; ++i)
            {
                real h_f = bed_h_buf[i];
                real h_allowed;
                real excess_h;
                real excess_m;
                real weight_sum = 0.0;
                real area_f;

                if (h_f <= 0.0)
                    continue;

                f = face_list[i];
                F_AREA(A, f, t);
                area_f = NV_MAG(A);
                if (area_f <= 1.0e-20)
                    continue;

                h_allowed = (h_f < H_MAX) ? h_f : H_MAX;
                for (k = 0; k < neighbor_count[i]; ++k)
                {
                    real h_g = bed_h_buf[neighbor_index[i][k]];
                    real local_allowed;

                    if (h_g >= h_f || neighbor_dist[i][k] <= 1.0e-10)
                        continue;

                    local_allowed = h_g + tan_theta * neighbor_dist[i][k];
                    if (local_allowed < h_allowed)
                        h_allowed = local_allowed;
                }

                if (h_allowed >= h_f - 1.0e-20)
                    continue;

                excess_h = h_f - h_allowed;
                excess_m = excess_h * RHO_B * area_f * TRANSFER_COEF;

                for (k = 0; k < neighbor_count[i]; ++k)
                {
                    j = neighbor_index[i][k];
                    if (bed_h_buf[j] < h_f)
                        weight_sum += h_f - bed_h_buf[j];
                }

                if (weight_sum <= 1.0e-20)
                    continue;

                for (k = 0; k < neighbor_count[i]; ++k)
                {
                    real transfer_m;
                    real area_g;

                    j = neighbor_index[i][k];
                    if (bed_h_buf[j] >= h_f)
                        continue;

                    F_AREA(A, face_list[j], t);
                    area_g = NV_MAG(A);
                    if (area_g <= 1.0e-20)
                        continue;

                    transfer_m = excess_m * (h_f - bed_h_buf[j]) / weight_sum;
                    delta_h_out_buf[i] += transfer_m / (RHO_B * area_f);
                    delta_h_in_buf[j] += transfer_m / (RHO_B * area_g);
                }
            }

            for (i = 0; i < face_count; ++i)
            {
                real h_new;

                f = face_list[i];
                h_new = bed_h_buf[i] - delta_h_out_buf[i] + delta_h_in_buf[i];
                F_UDMI(f, t, UDM_BED_HEIGHT) = (h_new > 0.0) ? h_new : 0.0;
                F_UDMI(f, t, UDM_DELTA_H) =
                    delta_h_buf[i] - delta_h_out_buf[i] + delta_h_in_buf[i];
            }
        }

        /* Step 3: make final height and total mass available to cell contours. */
        sync_final_bed_height_to_cells(t);
    }
#endif

    last_morph_time = current_time;
}
