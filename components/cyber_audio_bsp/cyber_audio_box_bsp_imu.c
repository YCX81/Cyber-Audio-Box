#include "bsp_priv.h"
#include "qmi8658.h"

static const char* TAG = "BSP_IMU";

static qmi8658_dev_t imu_dev = {0};
static bool imu_initialized = false;

esp_err_t bsp_imu_init(void)
{
    if (imu_initialized == true) {
        return ESP_OK;
    }
    ESP_RETURN_ON_ERROR(
        qmi8658_init(&imu_dev, bsp_i2c_get_handle(), BSP_QMI8658_I2C_ADDR), TAG,
        "IMU initialized failed");
    ESP_RETURN_ON_ERROR(qmi8658_set_accel_range(&imu_dev, QMI8658_ACCEL_RANGE_8G),
                        TAG, "IMU set accel range failed");
    ESP_RETURN_ON_ERROR(qmi8658_set_accel_odr(&imu_dev, QMI8658_ACCEL_ODR_500HZ),
                        TAG, "IMU set accel ODR failed");
    ESP_RETURN_ON_ERROR(
        qmi8658_set_gyro_range(&imu_dev, QMI8658_GYRO_RANGE_2048DPS), TAG,
        "IMU set gyro range failed");
    ESP_RETURN_ON_ERROR(qmi8658_set_gyro_odr(&imu_dev, QMI8658_GYRO_ODR_500HZ),
                        TAG, "IMU set gyro ODR failed");
    ESP_RETURN_ON_ERROR(qmi8658_enable_accel(&imu_dev, true), TAG,
                        "IMU enable accel failed");
    ESP_RETURN_ON_ERROR(qmi8658_enable_gyro(&imu_dev, true), TAG,
                        "IMU enable gyro failed");

    imu_initialized = true;

    return ESP_OK;
}

esp_err_t bsp_imu_read(bsp_imu_data_t* data)
{
    if (data == NULL || imu_initialized == false) {
        return ESP_FAIL;
    }
    bool imu_ready = false;
    ESP_RETURN_ON_ERROR(qmi8658_is_data_ready(&imu_dev, &imu_ready), TAG,
                        "IMU read data is ready failed");
    if (imu_ready == false) {
        return ESP_FAIL;
    }
    ESP_RETURN_ON_ERROR(
        qmi8658_read_accel(&imu_dev, &data->acc_x, &data->acc_y, &data->acc_z),
        TAG, "IMU read accel data failed");
    ESP_RETURN_ON_ERROR(
        qmi8658_read_gyro(&imu_dev, &data->gyro_x, &data->gyro_y, &data->gyro_z),
        TAG, "IMU read gyro data failed");
    return ESP_OK;
}
