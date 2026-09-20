/* ============================================================
 * 剪切风进口 UDF (Power-Law Wind Profile)
 * 
 * 模型: 大气边界层风速廓线
 *   U(y) = U_ref * (y / z_ref)^alpha
 *
 * 参数:
 *   Z_REF  = 10.0 m   参考高度
 *   U_REF  = 5.0 m/s  参考风速
 *   ALPHA  = 0.14     幂律指数 (开阔地形)
 *
 * 方向: Y 轴为高度方向, 风沿 X 轴正方向
 * 适用边界: velocity-inlet (inlet)
 * ============================================================ */

#include "udf.h"

#define Z_REF   10.0    /* 参考高度 (m) */
#define U_REF   5.0     /* 参考风速 (m/s) */
#define ALPHA   0.14    /* 幂律指数 */

/* ---------- X 方向风速廓线 (u 分量) ---------- */
DEFINE_PROFILE(wind_x_velocity, thread, position)
{
    real x[ND_ND];
    real y;
    face_t f;

    begin_f_loop(f, thread)
    {
        F_CENTROID(x, f, thread);
        y = x[1];  /* Y 轴为高度方向 */

        if (y <= 0.0)
            F_PROFILE(f, thread, position) = 0.0;
        else
            F_PROFILE(f, thread, position) = U_REF * pow(y / Z_REF, ALPHA);
    }
    end_f_loop(f, thread)
}

/* ---------- (可选) Y 方向风速 = 0 ---------- */
DEFINE_PROFILE(wind_y_velocity, thread, position)
{
    face_t f;

    begin_f_loop(f, thread)
    {
        F_PROFILE(f, thread, position) = 0.0;
    }
    end_f_loop(f, thread)
}

/* ---------- (可选) Z 方向风速 = 0 ---------- */
DEFINE_PROFILE(wind_z_velocity, thread, position)
{
    face_t f;

    begin_f_loop(f, thread)
    {
        F_PROFILE(f, thread, position) = 0.0;
    }
    end_f_loop(f, thread)
}
