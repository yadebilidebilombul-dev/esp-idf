| Supported Targets | ESP32 | ESP32-C2 | ESP32-C3 | ESP32-C5 | ESP32-C6 | ESP32-C61 | ESP32-H2 | ESP32-H21 | ESP32-H4 | ESP32-P4 | ESP32-S2 | ESP32-S3 |
| ----------------- | ----- | -------- | -------- | -------- | -------- | --------- | -------- | --------- | -------- | -------- | -------- | -------- |

# TB6612FNG Simple Control Example

(See the README.md file in the upper level `examples` directory for more information about examples.)

This example shows how to control a TB6612FNG dual brushed DC motor driver with ESP-IDF. It uses the [LEDC](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/peripherals/ledc.html) peripheral to generate PWM on `PWMA` and `PWMB`, and standard GPIO outputs for `AIN1`, `AIN2`, `BIN1`, `BIN2`, and `STBY`.

The example is intentionally simple: after boot it prints a short command format to the serial console. You can then send one command line to run the left or right motor for a fixed time.

This is useful as a bring-up example for:

* verifying TB6612FNG wiring
* checking PWM output and motor direction pins
* testing one motor channel at a time before integrating a larger robot or drive application

## How to Use Example

Before project configuration and build, be sure to set the correct chip target using `idf.py set-target <chip_name>`.

### Hardware Required

* An Espressif development board with a supported SoC
* A USB cable for power supply and programming
* A TB6612FNG-based motor driver board
* One or two brushed DC motors
* A motor power supply appropriate for the connected motor

The default pin mapping can be changed in `idf.py menuconfig`.

| TB6612FNG Signal | Default GPIO | Description |
| ---------------- | ------------ | ----------- |
| `PWMA`           | `GPIO19`     | PWM for right motor |
| `PWMB`           | `GPIO18`     | PWM for left motor |
| `AIN1`           | `GPIO13`     | Direction input A1 |
| `AIN2`           | `GPIO14`     | Direction input A2 |
| `BIN1`           | `GPIO12`     | Direction input B1 |
| `BIN2`           | `GPIO27`     | Direction input B2 |
| `STBY`           | `GPIO33`     | Standby control |

Connection overview:

```text
ESP board                    TB6612FNG board
---------                    ---------------
GND        ----------------> GND
3V3/logic   ----------------> VCC
GPIO19      ----------------> PWMA
GPIO18      ----------------> PWMB
GPIO13      ----------------> AIN1
GPIO14      ----------------> AIN2
GPIO12      ----------------> BIN1
GPIO27      ----------------> BIN2
GPIO33      ----------------> STBY

Motor supply ----------------> VM
Motor A      <--------------> AO1 / AO2
Motor B      <--------------> BO1 / BO2
```

> [!IMPORTANT]
> Connect the ESP board and the TB6612FNG board to a common GND.

### Configure the Project

Open the project configuration menu:

```bash
idf.py menuconfig
```

In the `Example Configuration` menu:

* adjust the GPIO mapping if your board uses different pins
* set the PWM frequency for the motor driver

### Build and Flash

Run:

```bash
idf.py -p PORT flash monitor
```

To exit the serial monitor, type `Ctrl-]`.

See the [Getting Started Guide](https://docs.espressif.com/projects/esp-idf/en/latest/get-started/index.html) for full steps to configure and use ESP-IDF to build projects.

## Example Output

If the example starts correctly, you should see output similar to:

```text
I (314) example: TB6612FNG example ready
I (314) example: Left motor  : channel 0 (PWMB/BIN1/BIN2)
I (324) example: Right motor : channel 1 (PWMA/AIN1/AIN2)
I (334) example: Command format: <channel> <direction> <speed> <duration_ms>
I (344) example: Example command: 0 1 200 1000
I (354) example: Waiting for serial commands...
```

Then send a command such as:

```text
0 1 200 1000
```

This means:

* channel `0`: left motor
* direction `1`: forward
* speed `200`: PWM duty from `0` to `255`
* duration `1000`: run time in milliseconds

After the delay expires, the example coasts the selected motor to a stop and waits for the next command.

## Troubleshooting

* If the motor does not move, first verify the motor power supply and the common GND connection.
* If the motor spins in the opposite direction, swap the motor wires or invert the direction interpretation in your own application.
* If flashing succeeds but the motor still does not respond, verify that the selected GPIOs are output-capable on the target chip and match your wiring.

For any technical queries, please open an [issue](https://github.com/espressif/esp-idf/issues) on GitHub. We will get back to you soon.
