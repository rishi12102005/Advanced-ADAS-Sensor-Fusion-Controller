# Advanced ADAS Sensor Fusion Controller

**Platform:** QNX Neutrino x86_64  
**Language:** C11  
**Concurrency:** POSIX pthreads  
**Project type:** Standalone software simulation

## 1. Project overview

This project demonstrates a periodic acquisition worker and a supervisor worker communicating through a mutex-protected shared state and a POSIX condition variable. The acquisition worker generates one pseudo-random confidence value and a simulated fault flag. The supervisor evaluates the sample against two thresholds and reports whether it should be classified as HIGH or NORMAL priority.

The program runs for 15 seconds by default. A runtime argument can be supplied to run it for 1 to 3600 seconds.

### Stated objective

> Fuse multiple sensor streams within deterministic deadlines to support collision-risk decisions.

### Actual implementation scope

The supplied source is a concurrency and threshold-monitoring demonstration, not a complete multi-sensor fusion algorithm. The startup banner lists camera confidence, IMU acceleration, and range as simulated inputs, but the implementation does not create three independent sensor streams or combine camera, IMU, and range measurements. It generates a single scalar confidence value in the range 0.00–100.00 and a simulated fault flag.

No physical camera, IMU, range sensor, vehicle bus, GPIO, I2C, SPI, ADC, or vehicle hardware is accessed. The program must be treated as a software simulation.

The priority rule is:

- HIGH if a simulated fault is present.
- HIGH if confidence is greater than or equal to 75.0.
- HIGH if confidence is less than or equal to 25.0.
- NORMAL otherwise.

These thresholds are configurable demonstration values. They are not validated automotive safety limits and must not be used for real vehicle-control decisions.

## 2. Repository contents

| File | Description |
|---|---|
| `Advanced ADAS Sensor Fusion Controller.c` | The supplied PS01 C program, renamed to the project title. Its program logic is retained. |
| `README.md` | Project purpose, environment requirements, build/run commands, architecture, source walkthrough, output explanation, and limitations. |

## 3. Development environment

The source is intended for:

- QNX Neutrino / QNX Software Development Platform (QNX SDP).
- QNX `qcc` compiler configured with the `gcc_ntox86_64` target variant.
- An x86_64 QNX target or QNX x86_64 runtime environment.
- POSIX threads and the standard QNX C library.

The commands below assume that the QNX SDP environment has been configured and that `qcc` is available in the terminal.

## 4. Build and execute

Open a QNX SDP terminal or a QNX Momentics build environment configured for x86_64. Change to the repository directory and compile:

```sh
qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -O2 -pthread "Advanced ADAS Sensor Fusion Controller.c" -o PS01
```

Run with the default 15-second duration:

```sh
./PS01
```

Run for a specified duration (valid range: 1–3600 seconds):

```sh
./PS01 15
```

The source file has the full project title as its filename. The generated executable is named `PS01`.

## 5. Architecture

The application consists of the main thread and two worker threads.

### Main thread

The main thread parses and validates the optional runtime argument, prints the configuration banner, creates the acquisition and supervisor threads, waits for the requested duration, initiates shutdown, joins both workers, and prints the final counters and state.

### Acquisition thread — `acquisition_task()`

The acquisition worker:

1. Generates a confidence sample.
2. Generates a simulated fault-injection flag.
3. Locks the shared-state mutex.
4. Checks whether the application is still running.
5. Increments the sequence and sample counters.
6. Publishes the latest confidence value and fault flag.
7. Signals the condition variable to wake the supervisor.
8. Unlocks the mutex.
9. Sleeps for the nominal 200 ms sample period.

### Supervisor thread — `supervisor_task()`

The supervisor worker:

1. Locks the shared-state mutex.
2. Waits while the program is running and no new sequence is available.
3. Copies the latest sequence, confidence value, and fault flag.
4. Unlocks the mutex.
5. Evaluates the alarm predicate.
6. Updates the alarm count and current alarm state under the mutex.
7. Prints the sample and its priority classification.

### Shared-state synchronization

The shared structure contains a `pthread_mutex_t` and a `pthread_cond_t`. The mutex protects shared fields from concurrent unsynchronized access. The condition variable allows the supervisor to sleep until the acquisition worker publishes new data instead of continuously polling.

The supervisor uses a predicate loop around `pthread_cond_wait()`. This is the correct synchronization pattern because condition-variable wakeups must be checked against the state predicate; a wakeup alone does not prove that new data is available.

### Data-flow outline

```text
Main thread
  ├── validate runtime
  ├── create acquisition worker
  ├── create supervisor worker
  ├── wait for duration
  ├── set running = 0 and broadcast shutdown
  ├── join workers
  └── print final summary

Acquisition worker
  ├── generate confidence and fault flag
  ├── lock shared state
  ├── publish sequence / value / fault
  ├── signal supervisor
  ├── unlock shared state
  └── sleep for 200 ms

Supervisor worker
  ├── lock shared state
  ├── wait for new sequence
  ├── copy latest sample
  ├── unlock shared state
  ├── evaluate fault and thresholds
  ├── update alarm state and count
  └── print sample classification
```

## 6. Detailed source walkthrough

The following map refers to the renamed source file. Line ranges are approximate if comments or formatting are subsequently changed.

| Source area | Function or construct | Explanation |
|---|---|---|
| Header comment | Project and build information | Identifies QNX Neutrino x86_64, the simulation scope, unavailable hardware interfaces, and build/run usage. |
| Feature-test macro | `_QNX_SOURCE` | Requests QNX-specific declarations where required by the platform headers. |
| Header includes | `errno.h`, `pthread.h`, `stdio.h`, `stdlib.h`, `string.h`, `time.h`, `unistd.h`, etc. | Provides error codes, thread and synchronization APIs, standard I/O and conversion functions, string formatting, time structures, and POSIX sleep declarations. |
| Configuration macros | `SAMPLE_PERIOD_MS`, `DEFAULT_DURATION_SEC`, `HIGH_THRESHOLD`, `LOW_THRESHOLD` | Define the nominal 200 ms sample period, 15-second default runtime, and inclusive high/low alarm limits. |
| Shared-state type | `shared_state_t` | Holds the mutex, condition variable, run flag, sequence number, latest confidence value, fault flag, alarm flag, sample count, and alarm count. |
| State initializer | `state` | Statically initializes the synchronization primitives and starts the simulation with counters and sample fields at zero. |
| RNG seed | `rng_state` | Provides a fixed initial state for the deterministic pseudo-random generator sequence. |
| Random generator | `next_random()` | Advances a linear-congruential generator using a fixed multiplier and increment. It is suitable only for this simple simulation, not cryptographic or safety use. |
| Confidence mapping | `random_value()` | Maps the generated integer into a double from 0.00 through 100.00 in 0.01 increments. |
| Timing helper | `sleep_ms()` | Converts milliseconds to seconds and nanoseconds for `nanosleep()`. If the sleep is interrupted with `EINTR`, it retries using the remaining request. |
| Producer worker | `acquisition_task()` | Generates the sample and injected fault, checks the run state, updates shared data and counters while holding the mutex, signals the condition variable, then sleeps. |
| Consumer worker | `supervisor_task()` | Waits for a new sample sequence, snapshots the shared data under the mutex, evaluates the alarm rule, updates state and prints a formatted output record. |
| Alarm predicate | `fault || value >= HIGH_THRESHOLD || value <= LOW_THRESHOLD` | Declares a high-priority event when a fault is injected or the confidence value reaches or crosses either threshold. |
| Output formatting | `printf()` and `fflush()` | Prints sequence, confidence, fault status, and priority. Flushing makes each record visible promptly. |
| Runtime parser | `parse_duration()` | Uses `strtol()`, checks conversion errors and trailing characters, and restricts the duration to 1–3600 seconds. If no argument is supplied, it returns the default. |
| Application entry point | `main()` | Validates runtime, prints the banner, starts the worker threads, manages shutdown and joins, and prints the final summary. |
| Thread creation error paths | `pthread_create()` checks | Report thread-creation failures. If supervisor creation fails after acquisition has started, the program signals acquisition to stop and joins it before returning. |
| Shutdown sequence | `running = 0`, condition broadcast, `pthread_join()` | Stops the workers and wakes a supervisor blocked on the condition variable, then waits for both threads to finish. |
| Final summary | Summary `printf()` calls | Reports samples, high-priority events, last monitored value, final alarm state, and the software-simulation completion status. |

## 7. Key parameters and state variables

| Identifier | Type | Meaning |
|---|---|---|
| `SAMPLE_PERIOD_MS` | Macro | Nominal acquisition sleep interval: 200 ms. |
| `DEFAULT_DURATION_SEC` | Macro | Default execution time: 15 seconds. |
| `HIGH_THRESHOLD` | Macro | Upper inclusive alarm threshold: 75.0. |
| `LOW_THRESHOLD` | Macro | Lower inclusive alarm threshold: 25.0. |
| `sequence` | `unsigned long` | Sequence number assigned to each published sample. |
| `value` | `double` | Latest simulated confidence value. |
| `fault` | `int` | Boolean-style simulated fault indicator (0 or 1). |
| `alarm` | `int` | Current supervisor classification (0 = normal, 1 = high priority). |
| `samples` | `unsigned long` | Number of samples published by acquisition. |
| `alarms` | `unsigned long` | Number of samples classified as high priority by the supervisor. |
| `last_sequence` | `unsigned long` | Supervisor's previous sequence, used to detect new data. |

## 8. Alarm and priority logic

Let:

- (C) be the generated confidence value.
- (F) be the simulated fault flag, where 1 indicates a fault.
- (H = 75.0) be the upper threshold.
- (L = 25.0) be the lower threshold.
- (A) be the alarm predicate.

The implemented rule is:

[
A = F \lor (C \ge H) \lor (C \le L)
]

The priority is:

[
P =
\begin{cases}
\text{HIGH}, & A = 1 \\
\text{NORMAL}, & A = 0
\end{cases}
]

The comparisons are inclusive. A value exactly equal to 25.0 or 75.0 is HIGH. A fault produces HIGH regardless of the confidence value.

This is a rule-based threshold classifier. It does not calculate collision probability, time-to-collision, trajectory intersection, or braking/steering commands.

## 9. Interpreting program output

A sample record follows this pattern:

```text
[PS01] seq=1 | fusion confidence=XX.XX | sensor_fault=NO | priority=NORMAL
```

- `[PS01]` identifies the problem statement.
- `seq` is the monotonically increasing acquisition sequence.
- `fusion confidence` is the generated scalar value. In this implementation, it is not calculated by combining multiple sensor measurements.
- `sensor_fault` reports whether the acquisition worker injected a fault flag for that sample.
- `priority` is HIGH when the fault flag is set or either threshold is reached; otherwise it is NORMAL.

The final summary reports the total number of samples published, the number classified HIGH, the most recently published confidence value, the last supervisor alarm state, and successful completion of the software simulation.

The exact sample count can vary because thread scheduling, console output, virtual-machine load, and shutdown timing affect how many 200 ms cycles complete during the selected runtime. The pseudo-random generator starts with a fixed seed, but runtime scheduling can affect how many generated values are observed.

## 10. Real-time and concurrency considerations

This program demonstrates periodic work, producer/consumer synchronization, and orderly shutdown. It does **not** prove hard real-time deadline compliance.

`nanosleep()` requests a delay; it does not guarantee wakeup at an exact instant. The source does not configure QNX scheduling policy or thread priority, CPU affinity, deadline monitoring, or worst-case execution-time bounds. Those properties would require explicit configuration, measurement, and analysis on the target system.

The shared-state mutex protects the program's shared fields. The condition variable avoids busy polling, and the supervisor copies the sample while holding the mutex before performing classification outside the critical section.

The design is a latest-value mailbox, not a lossless FIFO. If acquisition publishes multiple samples before the supervisor runs, an intermediate value can be overwritten before it is processed.

## 11. Implementation limitations

The following features are not implemented in the supplied source:

1. Independent camera, IMU, and range acquisition streams or device drivers.
2. Timestamp synchronization and alignment across sensors.
3. A defined fusion estimator such as a weighted estimator, Bayesian filter, or Kalman filter.
4. Sensor calibration, coordinate transformations, uncertainty propagation, and stale-data detection.
5. A collision-risk model such as time-to-collision or predicted trajectory intersection.
6. QNX real-time scheduling configuration, deadline-miss detection, and measured worst-case execution time.
7. Automotive functional-safety analysis, fault-containment design, diagnostics coverage, or vehicle validation.

A future implementation should define each sensor's units and coordinate frames, timestamp and buffer each stream, specify the estimator and its uncertainty model, validate it against synthetic and recorded scenarios, and measure deadline behavior on the intended QNX target. Until those steps are implemented and validated, this project should remain identified as a software simulation.

## 12. License and safe use

No license was specified in the supplied source. Without a license file, this repository does not grant an explicit open-source license. This code is intended as a learning and simulation example. It must not be deployed in a real vehicle or other safety-critical system.
