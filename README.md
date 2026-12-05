# Advanced ADAS Sensor Fusion Controller

A beginner-friendly QNX Neutrino x86_64 C program demonstrating two POSIX worker threads: one publishes simulated samples, and another checks those samples against simple alarm thresholds.

> **Important scope note:** Despite the project title and startup banner, the supplied source does not read or fuse separate camera, IMU, and range sensor streams. It generates one pseudo-random confidence value (0.00–100.00) and one pseudo-random fault flag, then applies a threshold rule. This is a multithreading and monitoring simulation inspired by an ADAS problem statement, not a complete ADAS controller or real sensor-fusion algorithm.

## Start here: understand the program in plain language

Imagine one worker repeatedly writing the latest reading on a shared board while another worker watches the board and checks whether the reading needs attention. A coordinator starts both workers, lets them run for a selected time, tells them to stop, and prints a summary.

That is the basic shape of this program:

1. The **main thread** checks the run duration and starts two worker threads.
2. The **acquisition thread** generates a confidence value and a simulated fault flag.
3. It stores those values in shared memory, increases the sample sequence and sample counter, and signals that new information is available.
4. The **supervisor thread** wakes up, copies the latest available sample, and checks the fault flag and confidence thresholds.
5. It prints either `HIGH` or `NORMAL`.
6. The main thread waits for the selected duration, requests shutdown, wakes the supervisor if it is waiting, joins both worker threads, and prints the final summary.

The shared memory is protected by a **mutex** (think of it as a key that prevents both workers from changing or reading the shared values at the same time). A **condition variable** (think of it as a bell) notifies the supervisor when the acquisition thread publishes new information.

## What causes a HIGH-priority event?

The code applies this rule:

```text
HIGH when:
    a simulated fault is present
    OR confidence is >= 75.0
    OR confidence is <= 25.0

NORMAL otherwise.
```

| Confidence value | Fault flag | Result |
|---:|---|---|
| 50.00 | NO | NORMAL |
| 20.00 | NO | HIGH |
| 25.00 | NO | HIGH |
| 75.00 | NO | HIGH |
| 90.00 | NO | HIGH |
| 50.00 | YES | HIGH |

Both thresholds are inclusive. A fault flag produces HIGH even when the value is between the thresholds. These values are demonstration settings, not validated automotive safety limits.

## Read the complete beginner walkthrough

The detailed guide explains the program from startup to shutdown, including:

- How `main()` starts and coordinates the threads.
- How the pseudo-random confidence value is generated, step by step.
- How the simulated fault flag is created.
- What the acquisition thread does during every cycle.
- What the supervisor checks and how the alarm decision works.
- How the mutex and condition variable coordinate the two threads.
- What every output field and final-summary counter means.
- Why sequence numbers can be skipped.
- What the timing and real-time limitations are.
- What is missing before this could become a genuine multi-sensor ADAS implementation.

**[Open the full beginner-friendly explanation: HOW_THE_PROGRAM_WORKS.md](HOW_THE_PROGRAM_WORKS.md)**

## What the output means

A typical line looks like this:

```text
[PS01] seq=12 | fusion confidence= 82.40 | sensor_fault=NO | priority=HIGH
```

- `seq=12`: the sample's publication sequence number.
- `fusion confidence=82.40`: the generated synthetic score. It is not a score calculated by combining separate sensor measurements.
- `sensor_fault=NO`: the injected software fault flag was not set.
- `priority=HIGH`: the score reached the upper threshold.

The source's final summary prints a field named `Samples processed`. In the actual code, that counter is incremented by the acquisition thread when it **publishes** a sample. It does not prove that the supervisor evaluated every published sample. The program uses one shared latest-value slot rather than a queue, so the supervisor can skip sequence numbers if it falls behind. The detailed walkthrough explains this behavior.

## Build and run in QNX Momentics / QNX SDP

The source targets QNX Neutrino x86_64 and uses POSIX pthreads. In a QNX SDP terminal configured for the x86_64 target, run:

```sh
qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -O2 -pthread "Advanced ADAS Sensor Fusion Controller.c" -o PS01
```

Run for the default 15 seconds:

```sh
./PS01
```

Run for a selected duration from 1 to 3600 seconds:

```sh
./PS01 30
```

The build command creates an executable named `PS01`. The source filename contains spaces, so keep it in quotation marks.

## Repository files

| File | Purpose |
|---|---|
| `Advanced ADAS Sensor Fusion Controller.c` | Supplied PS01 C source, renamed to the project title. |
| `README.md` | Project overview, plain-language summary, decision rule, output interpretation, and build commands. |
| `HOW_THE_PROGRAM_WORKS.md` | Full beginner-friendly, step-by-step explanation of the actual program behavior and its limitations. |

## What this program teaches

- Creating and joining POSIX threads.
- Dividing work between a producer and a consumer.
- Protecting shared data using a mutex.
- Waiting for notifications using a condition variable.
- Publishing and identifying samples with a sequence number.
- Applying a simple rule-based threshold decision.
- Coordinating an orderly shutdown.

## What it does not implement

The supplied source does not implement independent camera, IMU, or range acquisition; sensor timestamp synchronization; calibration; a fusion estimator; collision probability; time-to-collision; trajectory prediction; braking or steering commands; QNX real-time scheduling configuration; deadline monitoring; or automotive safety validation.

The 200 ms sleep is a requested delay, not proof of an exact periodic deadline. The current shared-state design is a latest-value mailbox rather than a lossless sample queue. These limitations are explained in the walkthrough.

This repository is a learning and software-simulation example. It must not be used to control a real vehicle or any safety-critical system.
