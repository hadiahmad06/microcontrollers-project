// [AI-GENERATED: Claude Code]
/* Stand-in for imu_fusion.h, transcribed from MODE5_spec.md section 2 (harness proof only). */
#ifndef IMU_FUSION_H
#define IMU_FUSION_H
#include <stdint.h>
#include <stdbool.h>
#define IMU_CAL_SKIP 20
#define IMU_CAL_N    64
#define IMU_ALPHA_DIV 64
#define IMU_G_CLAMP  65535
#define IMU_D_CLAMP  8192
#define IMU_TURN     205887
typedef struct {
    int32_t g[3];
    int32_t bias_sum[3];
    int16_t bias[3];
    int32_t heading;
    uint8_t cal_n;
} imu_t;
typedef struct { int16_t grav[3]; int16_t lin[3]; uint16_t heading; } imu_out_t;
/** Restart the filter. @param m state @return None. */
void imu_init(imu_t *m);
/** One sample. @param m state @param a accel @param w gyro @param out outputs @return true when out was written. */
bool imu_feed(imu_t *m, const int16_t a[3], const int16_t w[3], imu_out_t *out);
#endif
// [END AI-GENERATED]
