/* =========================================================
   sand_bed_deposition_v3.c
   Fluent 24.2 / 2ddp or 3ddp

   目的：让 DPM 在 sand bed 面上沉积的沙粒质量，
         能在 Fluent 后处理里用云图 (Contours) 显示出来。

   为什么 v2 看不到云图（根本原因）：
     - v2 只把质量写进 F_UDMI (面 UDM)。
     - Fluent 是 cell-centered solver，Contours / Vectors /
       Monitors 读的都是 cell 数据 (C_UDMI)。
     - 面 UDM 只在 UDF 内部计算时可用，不参与后处理显示，
       所以云图里永远是 0 或者干脆没有可选项。
     - 官方做法（见 UDF Manual 的 DEFINE_DPM_EROSION 示例）：
       写 F_UDMI 之后，再把它拷进壁面相邻 cell 的 C_UDMI。

   v3 相对 v2 的改动：
     1) DPM_BC 里同时写 F_UDMI 和相邻 cell 的 C_UDMI  -> 云图有数据
     2) 质量按 parcel 总质量计：TP_MASS * TP_N
     3) 删掉每颗粒子都打印的 Message（百万粒子会刷爆控制台、
        并严重拖慢求解）
     4) 初始化时同时清零整个 domain 的 cell UDM
     5) 返回 PATH_ABORT（24.2 没有 PATH_TRAP 这个值），粒子终止于壁面
     6) 新增 check_cell_udm_v3，用命令行确认 UDM 里真的有数

   使用前必须在 Fluent 里做的配置（缺一不可）：
     a) Define -> User-Defined -> Memory
          Number of User-Defined Memory Locations      >= 5   (cell UDM)
          Number of User-Defined Face Memory Locations >= 5   (face UDM)
        (face UDM 数量不够时，UDF 里的 F_UDMI 会访问越界内存)
     b) 编译并加载本 UDF
     c) DPM 边界条件：sand bed 那个 wall 的
          Discrete Phase BC Type = user-defined
          函数名选 sand_bed_deposition_v3
     d) 计算前执行一次 Execute On Demand -> init_sand_bed_udm_v3
     e) 后处理：Results -> Graphics -> Contours
          Contours of = User Defined Memory... -> UDM-0 / UDM-1
   ========================================================= */

#include "udf.h"
#include "dpm.h"
#include "mem.h"

/* ---- UDM 索引（cell UDM 与 face UDM 是两套独立内存，索引可重用）---- */
#define UDM_M_CYCLE             0
#define UDM_M_TOTAL             1
#define UDM_DELTA_H             2
#define UDM_BED_HEIGHT          3
#define UDM_BED_HEIGHT_INITIAL  4
#define N_UDM_V3                5   /* 不能叫 N_UDM: Fluent 内部 models.h 已占用该名字 */

#define SAND_BED_ZONE_ID        28
#define INITIAL_BED_HEIGHT      0.0

/* 每个节点上的累计俘获质量（并行时用 PRF_GRSUM1 求和） */
static real M_DPM_trap_global = 0.0;

/* =========================================================
   1) DPM 边界条件
      - t : 粒子撞上的那个 face thread
      - f : face 索引
      （不是 cell，也不是 cell thread！）

      沉积质量同时写两份：
        F_UDMI : 面内存，留给后续 UDF / 形态学变形用
        C_UDMI : 壁面相邻 cell，云图看的就是这个
   ========================================================= */
DEFINE_DPM_BC(sand_bed_deposition_v3, tp, t, f, f_normal, dim)
{
    real     mp;
    cell_t   c0;
    Thread  *t0;

    /* parcel 总质量 = 单颗粒子质量 x parcel 内粒子数 */
    mp = TP_MASS(tp) * TP_N(tp);

    if (mp > 0.0)
    {
        /* --- 面 UDM --- */
        F_UDMI(f, t, UDM_M_CYCLE) += mp;
        F_UDMI(f, t, UDM_M_TOTAL) += mp;

        /* --- 相邻 cell 的 cell UDM（云图数据源）--- */
        c0 = F_C0(f, t);        /* 该 face 的 C0 cell        */
        t0 = THREAD_T0(t);      /* 该 face 的 C0 cell thread */

        C_UDMI(c0, t0, UDM_M_CYCLE) += mp;
        C_UDMI(c0, t0, UDM_M_TOTAL) += mp;

        M_DPM_trap_global += mp;
    }

    /* PATH_ABORT: 轨迹在壁面终止（沉积）。
       24.2 的 Path_Status 枚举是 PATH_END / PATH_FINAL_STEP /
       PATH_ACTIVE / PATH_BREAK / PATH_ABORT / PATH_STOP，
       没有 PATH_TRAP，所以这里用 PATH_ABORT。
       （若想让 DPM summary 统计为 trapped，需把该边界的
         Discrete Phase BC Type 设为 trap，但那样 UDF 不会被
         调用，也就记不到沉积质量。） */
    return PATH_ABORT;
}


/* =========================================================
   2) 初始化 UDM
      计算前 Execute On Demand 调用一次。
      同时清掉整个 domain 的 cell UDM，避免云图里残留旧数据。
   ========================================================= */
DEFINE_ON_DEMAND(init_sand_bed_udm_v3)
{
    Domain  *domain;
    Thread  *t;
    Thread  *tc;
    face_t   f;
    cell_t   c;
    int      i;

    domain = Get_Domain(1);

#if !RP_HOST
    /* --- 整个流场 cell UDM 清零 --- */
    thread_loop_c(tc, domain)
    {
        begin_c_loop(c, tc)
        {
            for (i = 0; i < N_UDM_V3; i++)
                C_UDMI(c, tc, i) = 0.0;
        }
        end_c_loop(c, tc)
    }
#endif

    t = Lookup_Thread(domain, SAND_BED_ZONE_ID);

    if (t == NULL)
    {
        Message0("\n");
        Message0("ERROR: sand bed zone not found, Zone ID = %d\n",
                 SAND_BED_ZONE_ID);
        Message0("请确认 sand bed 边界的实际 zone id。\n\n");
        return;
    }

#if !RP_HOST
    begin_f_loop(f, t)
    {
        for (i = 0; i < N_UDM_V3; i++)
            F_UDMI(f, t, i) = 0.0;

        F_UDMI(f, t, UDM_BED_HEIGHT)         = INITIAL_BED_HEIGHT;
        F_UDMI(f, t, UDM_BED_HEIGHT_INITIAL) = INITIAL_BED_HEIGHT;
    }
    end_f_loop(f, t)
#endif

    M_DPM_trap_global = 0.0;

    Message0("\n");
    Message0("========================================\n");
    Message0("sand bed UDM initialized (v3)\n");
    Message0("Zone ID           = %d\n", SAND_BED_ZONE_ID);
    Message0("Initial bed height= %g m\n", INITIAL_BED_HEIGHT);
    Message0("========================================\n\n");
}


/* =========================================================
   3) 自查：确认 cell UDM 里真的有数据
      如果这里 sum 已经是 0，说明问题在"数据没写进去"
      （UDM 没分配 / DPM_BC 没挂上 / zone id 不对）；
      如果这里 sum 很大、云图却是空的，说明问题在显示设置。
   ========================================================= */
DEFINE_ON_DEMAND(check_cell_udm_v3)
{
    Domain  *domain;
    Thread  *tc;
    cell_t   c;
    real     v;
    real     local_sum = 0.0;
    real     local_max = 0.0;
    real     global_sum;
    real     global_max;

    domain = Get_Domain(1);

#if !RP_HOST
    thread_loop_c(tc, domain)
    {
        if (!FLUID_THREAD_P(tc))
            continue;

        begin_c_loop_int(c, tc)
        {
            v = C_UDMI(c, tc, UDM_M_TOTAL);

            local_sum += v;

            if (v > local_max)
                local_max = v;
        }
        end_c_loop_int(c, tc)
    }
#endif

#if RP_NODE
    global_sum = PRF_GRSUM1(local_sum);
    global_max = PRF_GRHIGH1(local_max);  /* 24.2: 全局最大是 PRF_GRHIGH1，没有 PRF_GRMAX */

    if (I_AM_NODE_ZERO_P)
    {
        Message0("\n");
        Message0("========================================\n");
        Message0("CELL UDM CHECK (UDM_M_TOTAL)\n");
        Message0("sum = %g kg\n", global_sum);
        Message0("max = %g kg\n", global_max);
        Message0("========================================\n\n");
    }
#else
    global_sum = local_sum;
    global_max = local_max;

    Message0("\n");
    Message0("========================================\n");
    Message0("CELL UDM CHECK (UDM_M_TOTAL)\n");
    Message0("sum = %g kg\n", global_sum);
    Message0("max = %g kg\n", global_max);
    Message0("========================================\n\n");
#endif
}


/* =========================================================
   4) 报告全局俘获质量
   ========================================================= */
DEFINE_ON_DEMAND(report_global_trap_mass_v3)
{
    real local_mass;
    real global_mass;

    local_mass = M_DPM_trap_global;

#if RP_NODE
    /* PRF_GRSUM1 是集合通信，所有 node 都必须调用 */
    global_mass = PRF_GRSUM1(local_mass);

    if (I_AM_NODE_ZERO_P)
    {
        Message0("\n");
        Message0("========================================\n");
        Message0("Global DPM trap mass = %g kg\n", global_mass);
        Message0("========================================\n\n");
    }
#else
    global_mass = local_mass;

    Message0("\n");
    Message0("========================================\n");
    Message0("Global DPM trap mass = %g kg\n", global_mass);
    Message0("========================================\n\n");
#endif
}


/* =========================================================
   5) 清零本时间步的 cycle 计量
      稳态 DPM 每轮 DPM iteration 都会重新追踪粒子，
      UDM_M_CYCLE 会不断累加。如果只想看"本次"的分布，
      在每轮 DPM 迭代前调用它。
      （UDM_M_TOTAL 不清，保留全程累计值）
   ========================================================= */
DEFINE_ON_DEMAND(reset_cycle_udm_v3)
{
    Domain  *domain;
    Thread  *t;
    Thread  *tc;
    face_t   f;
    cell_t   c;

    domain = Get_Domain(1);

#if !RP_HOST
    thread_loop_c(tc, domain)
    {
        begin_c_loop(c, tc)
        {
            C_UDMI(c, tc, UDM_M_CYCLE) = 0.0;
        }
        end_c_loop(c, tc)
    }
#endif

    t = Lookup_Thread(domain, SAND_BED_ZONE_ID);

    if (t != NULL)
    {
#if !RP_HOST
        begin_f_loop(f, t)
        {
            F_UDMI(f, t, UDM_M_CYCLE) = 0.0;
        }
        end_f_loop(f, t)
#endif
    }

    Message0("cycle UDM reset (v3)\n");
}
