/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *TAG = "example";

#define EXAMPLE_PWM_RESOLUTION       LEDC_TIMER_8_BIT
#define EXAMPLE_PWM_MAX_DUTY         ((1U << LEDC_TIMER_8_BIT) - 1U)
#define EXAMPLE_LEFT_PWM_GPIO        CONFIG_EXAMPLE_TB6612FNG_PWMB_GPIO
#define EXAMPLE_RIGHT_PWM_GPIO       CONFIG_EXAMPLE_TB6612FNG_PWMA_GPIO
#define EXAMPLE_RIGHT_IN1_GPIO       CONFIG_EXAMPLE_TB6612FNG_AIN1_GPIO
#define EXAMPLE_RIGHT_IN2_GPIO       CONFIG_EXAMPLE_TB6612FNG_AIN2_GPIO
#define EXAMPLE_LEFT_IN1_GPIO        CONFIG_EXAMPLE_TB6612FNG_BIN1_GPIO
#define EXAMPLE_LEFT_IN2_GPIO        CONFIG_EXAMPLE_TB6612FNG_BIN2_GPIO
#define EXAMPLE_STBY_GPIO            CONFIG_EXAMPLE_TB6612FNG_STBY_GPIO
#define EXAMPLE_PWM_FREQUENCY_HZ     CONFIG_EXAMPLE_TB6612FNG_PWM_FREQUENCY_HZ

typedef enum {
    EXAMPLE_MOTOR_LEFT = 0,
    EXAMPLE_MOTOR_RIGHT = 1,
} example_motor_channel_t;

typedef enum {
    EXAMPLE_DIRECTION_REVERSE = 0,
    EXAMPLE_DIRECTION_FORWARD = 1,
} example_motor_direction_t;

typedef enum {
    EXAMPLE_STOP_MODE_COAST = 0,
    EXAMPLE_STOP_MODE_BRAKE = 1,
} example_motor_stop_mode_t;

typedef struct {
    int pwm_gpio;
    int in1_gpio;
    int in2_gpio;
    ledc_channel_t ledc_channel;
    const char *name;
} example_motor_config_t;

static const example_motor_config_t s_motor_configs[] = {
    [EXAMPLE_MOTOR_LEFT] = {
        .pwm_gpio = EXAMPLE_LEFT_PWM_GPIO,
        .in1_gpio = EXAMPLE_LEFT_IN1_GPIO,
        .in2_gpio = EXAMPLE_LEFT_IN2_GPIO,
        .ledc_channel = LEDC_CHANNEL_0,
        .name = "left",
    },
    [EXAMPLE_MOTOR_RIGHT] = {
        .pwm_gpio = EXAMPLE_RIGHT_PWM_GPIO,
        .in1_gpio = EXAMPLE_RIGHT_IN1_GPIO,
        .in2_gpio = EXAMPLE_RIGHT_IN2_GPIO,
        .ledc_channel = LEDC_CHANNEL_1,
        .name = "right",
    },
};

static esp_err_t example_configure_gpio_output(gpio_num_t gpio_num)
{
    gpio_config_t io_config = {
        .pin_bit_mask = 1ULL << gpio_num,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    return gpio_config(&io_config);
}

static esp_err_t example_configure_pwm_channel(const example_motor_config_t *motor)
{
    ledc_channel_config_t channel_config = {
        .gpio_num = motor->pwm_gpio,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = motor->ledc_channel,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
        .hpoint = 0,
    };

    return ledc_channel_config(&channel_config);
}

static esp_err_t example_set_pwm_duty(const example_motor_config_t *motor, uint32_t duty)
{
    ESP_RETURN_ON_ERROR(ledc_set_duty(LEDC_LOW_SPEED_MODE, motor->ledc_channel, duty), TAG, "set duty failed");
    ESP_RETURN_ON_ERROR(ledc_update_duty(LEDC_LOW_SPEED_MODE, motor->ledc_channel), TAG, "update duty failed");
    return ESP_OK;
}

static esp_err_t example_stop_motor(example_motor_channel_t channel, example_motor_stop_mode_t stop_mode)
{
    const example_motor_config_t *motor = &s_motor_configs[channel];

    ESP_RETURN_ON_ERROR(example_set_pwm_duty(motor, 0), TAG, "stop duty failed");

    if (stop_mode == EXAMPLE_STOP_MODE_BRAKE) {
        ESP_RETURN_ON_ERROR(gpio_set_level(motor->in1_gpio, 1), TAG, "brake in1 failed");
        ESP_RETURN_ON_ERROR(gpio_set_level(motor->in2_gpio, 1), TAG, "brake in2 failed");
    } else {
        ESP_RETURN_ON_ERROR(gpio_set_level(motor->in1_gpio, 0), TAG, "coast in1 failed");
        ESP_RETURN_ON_ERROR(gpio_set_level(motor->in2_gpio, 0), TAG, "coast in2 failed");
    }

    return ESP_OK;
}

static esp_err_t example_drive_motor(example_motor_channel_t channel, example_motor_direction_t direction, uint32_t speed)
{
    const example_motor_config_t *motor = &s_motor_configs[channel];

    if (direction == EXAMPLE_DIRECTION_FORWARD) {
        ESP_RETURN_ON_ERROR(gpio_set_level(motor->in1_gpio, 1), TAG, "forward in1 failed");
        ESP_RETURN_ON_ERROR(gpio_set_level(motor->in2_gpio, 0), TAG, "forward in2 failed");
    } else {
        ESP_RETURN_ON_ERROR(gpio_set_level(motor->in1_gpio, 0), TAG, "reverse in1 failed");
        ESP_RETURN_ON_ERROR(gpio_set_level(motor->in2_gpio, 1), TAG, "reverse in2 failed");
    }

    return example_set_pwm_duty(motor, speed);
}

static esp_err_t example_init_tb6612fng(void)
{
    ledc_timer_config_t timer_config = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = EXAMPLE_PWM_RESOLUTION,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = EXAMPLE_PWM_FREQUENCY_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };

    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer_config), TAG, "timer config failed");
    ESP_RETURN_ON_ERROR(example_configure_gpio_output(EXAMPLE_STBY_GPIO), TAG, "stby gpio config failed");

    for (size_t i = 0; i < sizeof(s_motor_configs) / sizeof(s_motor_configs[0]); ++i) {
        ESP_RETURN_ON_ERROR(example_configure_gpio_output(s_motor_configs[i].in1_gpio), TAG, "in1 gpio config failed");
        ESP_RETURN_ON_ERROR(example_configure_gpio_output(s_motor_configs[i].in2_gpio), TAG, "in2 gpio config failed");
        ESP_RETURN_ON_ERROR(example_configure_pwm_channel(&s_motor_configs[i]), TAG, "pwm channel config failed");
        ESP_RETURN_ON_ERROR(example_stop_motor((example_motor_channel_t)i, EXAMPLE_STOP_MODE_COAST), TAG, "initial stop failed");
    }

    ESP_RETURN_ON_ERROR(gpio_set_level(EXAMPLE_STBY_GPIO, 1), TAG, "enable standby failed");
    return ESP_OK;
}

static bool example_parse_command(const char *line, example_motor_channel_t *channel, example_motor_direction_t *direction, uint32_t *speed, uint32_t *duration_ms)
{
    int channel_value = 0;
    int direction_value = 0;
    unsigned int speed_value = 0;
    unsigned int duration_value = 0;

    if (sscanf(line, "%d %d %u %u", &channel_value, &direction_value, &speed_value, &duration_value) != 4) {
        return false;
    }

    if ((channel_value != EXAMPLE_MOTOR_LEFT && channel_value != EXAMPLE_MOTOR_RIGHT) ||
        (direction_value != EXAMPLE_DIRECTION_REVERSE && direction_value != EXAMPLE_DIRECTION_FORWARD) ||
        speed_value > EXAMPLE_PWM_MAX_DUTY ||
        duration_value == 0) {
        return false;
    }

    *channel = (example_motor_channel_t)channel_value;
    *direction = (example_motor_direction_t)direction_value;
    *speed = speed_value;
    *duration_ms = duration_value;
    return true;
}

static void example_print_usage(void)
{
    ESP_LOGI(TAG, "TB6612FNG example ready");
    ESP_LOGI(TAG, "Left motor  : channel 0 (PWMB/BIN1/BIN2)");
    ESP_LOGI(TAG, "Right motor : channel 1 (PWMA/AIN1/AIN2)");
    ESP_LOGI(TAG, "Command format: <channel> <direction> <speed> <duration_ms>");
    ESP_LOGI(TAG, "Example command: 0 1 200 1000");
    ESP_LOGI(TAG, "Waiting for serial commands...");
}

void app_main(void)
{
    char line_buffer[64];

    setvbuf(stdin, NULL, _IONBF, 0);
    setvbuf(stdout, NULL, _IONBF, 0);

    ESP_ERROR_CHECK(example_init_tb6612fng());
    example_print_usage();

    while (true) {
        if (fgets(line_buffer, sizeof(line_buffer), stdin) == NULL) {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        if (strcmp(line_buffer, "\n") == 0 || strcmp(line_buffer, "\r\n") == 0) {
            continue;
        }

        example_motor_channel_t channel;
        example_motor_direction_t direction;
        uint32_t speed = 0;
        uint32_t duration_ms = 0;

        if (!example_parse_command(line_buffer, &channel, &direction, &speed, &duration_ms)) {
            ESP_LOGW(TAG, "Invalid command. Expected: <channel> <direction> <speed> <duration_ms>");
            continue;
        }

        ESP_LOGI(TAG, "Starting %s motor, direction=%d, speed=%" PRIu32 ", duration=%" PRIu32 " ms",
                 s_motor_configs[channel].name, direction, speed, duration_ms);
        ESP_ERROR_CHECK(example_drive_motor(channel, direction, speed));
        vTaskDelay(pdMS_TO_TICKS(duration_ms));
        ESP_ERROR_CHECK(example_stop_motor(channel, EXAMPLE_STOP_MODE_COAST));
        ESP_LOGI(TAG, "%s motor stopped", s_motor_configs[channel].name);
    }
}
