/**
 * @file imu_motion.h
 * @brief 低采样 IMU：息屏时识别拿起，番茄钟闹钟时识别晃动。
 */
#ifndef IMU_MOTION_H
#define IMU_MOTION_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float accel_g[3];
    float gyro_dps[3];
    bool valid;
} imu_sample_t;

/** 芯片已就绪时创建轮询任务。未贴 IMU 的旧板直接返回。 */
void imu_motion_start(void);

/** 最近一次成功采样的副本。未就绪时 valid=false。不碰 I2C。 */
void imu_motion_latest(imu_sample_t *out);

/**
 * 游戏敲击模式。打开后 IMU 任务把芯片切到 104 Hz、每 10 ms 读一次，并统计敲击；
 * 关闭后回到 26 Hz。这里只置标志，量程切换和 I2C 都在 IMU 任务里做，任何任务都能调用。
 */
void imu_motion_game_mode(bool on);

/** 敲击模式下累计的敲击次数，只增不减。调用方比较前后两次的值。 */
uint32_t imu_motion_knock_count(void);

#endif /* IMU_MOTION_H */
