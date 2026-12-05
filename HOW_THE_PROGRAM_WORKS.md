# How the Advanced ADAS Sensor Fusion Controller Program Works
## A beginner-friendly explanation of the actual C program

This guide explains the supplied PS01 program in plain language, from the moment it starts until it prints the final summary. It explains what each thread does, how the two threads communicate, how the confidence value is generated, how the HIGH/NORMAL decision is made, and what the output means.

Read this before treating the project title or startup banner as a description of all implemented features. The distinction between the stated problem and the actual code is important.

---

## 1. First, what is this program trying to demonstrate?

Imagine a small computer that repeatedly receives information, checks that information, and decides whether something should receive urgent attention.

A simple everyday example is a person watching a water tank:

- One person reads the water level every few seconds.
- That person writes the latest reading on a shared board.
- Another person watches the board.
- If the level is too low or too high, the second person raises an alert.
- The process continues until someone says, "Stop monitoring."

This C program follows a similar pattern, but it uses two software threads instead of two people:

1. The **acquisition thread** creates a sample and places it in shared memory.
2. The **supervisor thread** reads that sample, checks it against rules, and prints a priority.

The main thread starts both workers, lets them operate for a selected amount of time, stops them, and prints a summary.

The important learning topics are therefore:

- Repeated or periodic work.
- Creating and joining POSIX threads.
- Sharing information between threads.
- Protecting shared information with a mutex.
- Waking another thread with a condition variable.
- Applying threshold-based decision logic.
- Stopping multiple threads cleanly.

## 2. Important: what the current program really simulates

The project title and printed banner describe an Advanced Driver Assistance System (ADAS) sensor-fusion controller. The banner lists camera confidence, IMU acceleration, and range as simulated inputs.

However, the supplied C source does **not** implement three independent sensor streams. It does not read camera frames, IMU acceleration, or range measurements, and it does not combine three sensor values using a fusion algorithm.

What the code actually does is simpler:

- It generates one pseudo-random number between 0.00 and 100.00.
- It separately generates a simulated fault flag.
- It publishes those two values as one sample.
- It checks the number against the upper and lower thresholds, and checks whether the fault flag is set.
- It prints HIGH or NORMAL.

So, the program is best understood as a **QNX/POSIX multithreading and threshold-monitoring simulation inspired by an ADAS problem statement**. It is not a complete sensor-fusion controller and it does not make real collision-avoidance decisions.

No physical camera, IMU, range sensor, CAN bus, GPIO, I2C, SPI, ADC, steering system, braking system, or vehicle hardware is accessed.

---

## 3. The whole program in one picture

Think of the program as three people working together:

- The **main thread** is the coordinator. It starts the work and decides when the exercise ends.
- The **acquisition thread** is the reader. It creates new sample information.
- The **supervisor thread** is the checker. It examines available sample information and reports its decision.

The information moves like this:

```text
                  MAIN THREAD
                      |
          Reads duration and starts
             the two worker threads
                      |
          +-----------+-----------+
          |                       |
          v                       v
   ACQUISITION THREAD       SUPERVISOR THREAD
   (sample producer)        (sample checker)
          |                       ^
          |                       |
   Generate confidence            |
   Generate fault flag             |
          |                       |
          v                       |
   Lock shared state               |
   Store latest sample             |
   Increase sequence               |
   Increase sample count           |
   Signal condition variable ------+
   Unlock shared state
          |
   Sleep for nominal 200 ms
          |
   Repeat while running

          MAIN THREAD waits for the selected duration,
          sets running = 0, wakes the supervisor,
          joins both threads, and prints the summary.
```

The two worker threads do different jobs at the same time. This is the central idea of the program.

## 4. What happens when the program is started?

### Step 1 — The program checks how long it should run

Execution starts inside `main()`.

The first important call is:

```c
int duration = parse_duration(argc, argv);
```

The program needs to know how many seconds it should remain active.

- When no duration is supplied, it uses 15 seconds.
- When a duration is supplied, it accepts an integer from 1 to 3600.
- A value below 1, above 3600, or containing invalid text is rejected.

For example:

```sh
./PS01
```

uses the default 15 seconds.

```sh
./PS01 30
```

requests a 30-second run.

The `parse_duration()` function uses `strtol()` to convert the text into an integer. It checks whether conversion failed, whether the input contained unwanted trailing characters, and whether the result is within the permitted range.

If the duration is invalid, the program prints a usage message and exits instead of starting the workers.

### Step 2 — The program prints its configuration

The program prints a banner containing:

- Problem statement number: PS01.
- Project title.
- Stated objective.
- The input names displayed by the problem statement.
- The lower and upper threshold values.
- The selected runtime.
- The x86_64 and POSIX pthread environment description.

This banner describes the problem statement. It should not be read as proof that the code has implemented every listed sensor input. As explained earlier, the actual source generates one synthetic confidence value and one synthetic fault flag.

### Step 3 — The main thread creates the acquisition thread

The main thread calls:

```c
pthread_create(&acquisition_thread, NULL, acquisition_task, NULL);
```

In plain English, this means:

> Start another path of execution and tell it to begin running the function named acquisition_task.

A **thread** is an independent sequence of instructions running inside the same program. It shares the program's memory with the other threads, but it can execute work independently.

The new thread begins executing `acquisition_task()`.

The main thread then creates the supervisor thread in the same way:

```c
pthread_create(&supervisor_thread, NULL, supervisor_task, NULL);
```

The second worker starts executing `supervisor_task()`.

The two workers can now make progress independently. The operating system schedules their execution.

---

## 5. What does the acquisition thread do?

The acquisition thread is the program's **sample producer**. Its job is to create new information and make that information available to the supervisor.

The function is named:

```c
static void *acquisition_task(void *arg)
```

The function contains a loop that repeats until the shared `running` flag becomes zero.

### Step 5.1 — It generates a confidence value

The first operation is:

```c
double sample = random_value();
```

The function `random_value()` generates a value from 0.00 to 100.00.

For this simulation, imagine that the value is a simple score on a scale of 0 to 100:

- 0.00 means the bottom of the scale.
- 50.00 means the middle.
- 100.00 means the top.

This score is generated mathematically. It is not calculated from a camera image, an acceleration reading, or a distance measurement.

### Step 5.2 — How is the pseudo-random value created?

The program starts with a fixed initial number:

```c
static unsigned int rng_state = 0xa5100001U;
```

The function `next_random()` updates it using:

```c
rng_state = rng_state * 1664525U + 1013904223U;
```

You do not need to memorize these two constants to understand the program. Think of them as ingredients in a small mathematical recipe that produces the next number from the previous one.

The function returns the updated number.

Then `random_value()` performs:

```c
return (double)(next_random() % 10001U) / 100.0;
```

Break this into two easy operations:

1. `% 10001U` restricts the integer result to a remainder from 0 through 10000.
2. Dividing by 100.0 converts that remainder into a decimal score from 0.00 through 100.00.

For example:

| Integer remainder | After division | Generated score |
|---:|---:|---:|
| 0 | 0 / 100.0 | 0.00 |
| 2500 | 2500 / 100.0 | 25.00 |
| 5000 | 5000 / 100.0 | 50.00 |
| 7500 | 7500 / 100.0 | 75.00 |
| 10000 | 10000 / 100.0 | 100.00 |

The generator is **pseudo-random**. It produces a sequence that looks random for demonstration purposes, but it begins with a fixed seed. Therefore, the generated sequence starts the same way each time the program is run with this source. It is not a source of true physical randomness and is not suitable for security or safety-critical decisions.

### Step 5.3 — It generates a simulated fault flag

The next statement is:

```c
int injected_fault = ((next_random() % 37U) == 0U);
```

This creates a second piece of information.

The expression checks whether the generated integer has a remainder of zero when divided by 37.

- If the condition is true, `injected_fault` becomes 1.
- Otherwise, it becomes 0.

The program later displays these values as:

- `YES` when the flag is 1.
- `NO` when the flag is 0.

This is a software-generated fault-injection flag. It does not detect an actual broken camera, disconnected wire, failed IMU, bad range sensor, or hardware communication error.

### Step 5.4 — It locks the shared information area

The producer now needs to publish its values so that the supervisor can read them.

The code calls:

```c
pthread_mutex_lock(&state.lock);
```

A **mutex** is like a key to a shared notebook.

Only a thread holding the key is allowed to modify the protected shared information. The other thread must wait until the key is released.

Why is this needed?

Imagine that the acquisition thread is halfway through updating the sample while the supervisor tries to read it. Without protection, the supervisor could see a mixture of old and new information.

The mutex prevents the supervisor from reading the protected fields while the acquisition thread is updating them.

### Step 5.5 — It checks whether the program is still running

The code checks:

```c
if (!state.running)
```

The exclamation mark means NOT.

So this condition means:

> If the shared running flag is zero, the program is stopping.

If stopping has been requested, the acquisition thread unlocks the mutex and exits its loop.

If the program is still running, it continues publishing the sample.

### Step 5.6 — It publishes the new sample

The producer updates these shared fields:

```c
state.sequence++;
state.samples++;
state.value = sample;
state.fault = injected_fault;
```

Here is what each statement does:

- `state.sequence++`: increases the sample sequence number by one.
- `state.samples++`: increases the total number of samples published.
- `state.value = sample`: stores the latest confidence score.
- `state.fault = injected_fault`: stores the latest simulated fault flag.

A sequence number is similar to a serial number on a ticket. It helps the supervisor recognize that a newer sample has arrived.

### Step 5.7 — It notifies the supervisor

The producer calls:

```c
pthread_cond_signal(&state.changed);
```

A **condition variable** is like ringing a bell for another worker.

The acquisition thread has updated the shared information. It now signals that the information may have changed, so the supervisor can wake up and check it.

The producer then releases the mutex:

```c
pthread_mutex_unlock(&state.lock);
```

The shared state is now available to the other thread.

### Step 5.8 — It waits for the next sample cycle

Finally, the producer calls:

```c
sleep_ms(SAMPLE_PERIOD_MS);
```

The configured value is 200 milliseconds.

This is a requested sleep interval of 0.2 seconds. After the sleep finishes, the acquisition loop repeats and generates another sample.

The cycle is therefore:

1. Generate confidence.
2. Generate fault flag.
3. Publish the values.
4. Notify the supervisor.
5. Wait for the nominal 200 ms interval.
6. Repeat.

The interval is a requested delay, not a guarantee that every sample will occur exactly 200 ms apart.

---

## 6. What does the supervisor thread do?

The supervisor is the program's **sample checker**.

Its function is:

```c
static void *supervisor_task(void *arg)
```

It does not generate the confidence value. It waits for the acquisition thread to publish information and then evaluates the available sample.

### Step 6.1 — It remembers the last sequence it examined

At the start, the supervisor creates:

```c
unsigned long last_sequence = 0UL;
```

This is its private memory of the most recent sequence number it has handled.

Initially, it is zero because no sample has been processed by this supervisor thread.

### Step 6.2 — It locks the shared state

The supervisor calls:

```c
pthread_mutex_lock(&state.lock);
```

It needs to read the shared sequence, value, fault flag, and running flag safely.

### Step 6.3 — It waits when there is no new sample

The important condition is:

```c
while (state.running && state.sequence == last_sequence) {
    pthread_cond_wait(&state.changed, &state.lock);
}
```

In everyday language:

> While the program is still running and the sequence number has not changed, go to sleep and wait for the acquisition thread to signal that something has changed.

The supervisor does not need to repeatedly ask, "Is there a new sample? Is there a new sample? Is there a new sample?"

Instead, it waits for the condition variable.

The `pthread_cond_wait()` operation temporarily releases the mutex while the supervisor sleeps. When it wakes up, it reacquires the mutex before returning. The supervisor then checks the condition again.

The `while` loop is important. Waking up does not automatically prove that a new sample is available, so the code checks the actual shared-state condition.

### Step 6.4 — It checks whether shutdown has started

After the wait, the supervisor checks:

```c
if (!state.running)
```

If the main thread has requested shutdown, the supervisor unlocks the mutex and exits.

Otherwise, it copies the available sample information.

### Step 6.5 — It copies the sample information

The supervisor reads:

```c
value = state.value;
fault = state.fault;
sequence = state.sequence;
last_sequence = sequence;
```

This gives it a local copy of:

- The confidence score.
- The simulated fault flag.
- The sample's sequence number.

It also remembers the sequence number in `last_sequence`.

After copying, it releases the mutex:

```c
pthread_mutex_unlock(&state.lock);
```

Now the supervisor can perform its decision and print the result without holding the shared-state lock.

### Step 6.6 — It checks the alarm rule

This is the main decision statement:

```c
int alarm = fault || value >= HIGH_THRESHOLD || value <= LOW_THRESHOLD;
```

Read the rule as:

> Raise a HIGH-priority event if a fault exists, OR if the confidence score is at least 75, OR if the confidence score is at most 25.

The OR operator is written as `||` in C. It means that any one of the listed conditions is enough to make the complete condition true.

The thresholds are:

| Confidence value | Decision when there is no injected fault |
|---|---|
| 0.00 to 25.00, inclusive | HIGH |
| Above 25.00 and below 75.00 | NORMAL |
| 75.00 to 100.00, inclusive | HIGH |

The fault condition overrides the middle range. Even when the confidence score is 50.00, a fault flag of 1 produces HIGH.

Examples:

| Confidence | Fault flag | Why? | Output priority |
|---:|---|---|---|
| 50.00 | NO | Between the two limits and no fault | NORMAL |
| 20.00 | NO | At or below the lower limit | HIGH |
| 25.00 | NO | Exactly at the inclusive lower limit | HIGH |
| 75.00 | NO | Exactly at the inclusive upper limit | HIGH |
| 90.00 | NO | At or above the upper limit | HIGH |
| 50.00 | YES | Fault flag is enough to trigger the alarm | HIGH |

This rule may seem unusual because both very low and very high scores trigger HIGH. That is exactly what the supplied source implements. The source does not explain a real-world engineering interpretation for these two boundaries.

### Step 6.7 — It updates the alarm counters and current alarm state

The supervisor locks the shared state again:

```c
pthread_mutex_lock(&state.lock);
```

If the local alarm condition is true, it increments:

```c
state.alarms++;
```

This means one HIGH event has been counted by the supervisor.

It then stores the current classification:

```c
state.alarm = alarm;
```

Finally, it unlocks the mutex.

The distinction between `state.samples` and `state.alarms` is important:

- `state.samples` is increased by the acquisition thread whenever it publishes a sample.
- `state.alarms` is increased by the supervisor when it evaluates an available sample as HIGH.

They are counters maintained by different threads for different events.

### Step 6.8 — It prints the result

The supervisor prints a line similar to:

```text
[PS01] seq=12 | fusion confidence= 82.40 | sensor_fault=NO | priority=HIGH
```

The line tells us:

- `[PS01]`: identifies the program/problem number.
- `seq=12`: identifies the sample sequence number.
- `fusion confidence=82.40`: displays the generated score.
- `sensor_fault=NO`: no injected fault was set for this sample.
- `priority=HIGH`: the score reached the upper alarm boundary.

The program uses `fflush(stdout)` after printing. This asks the C library to send buffered output to the terminal promptly instead of waiting for a later buffer flush.

After printing, the supervisor returns to the beginning of its loop and waits for another new sequence.

---

## 7. How do the two threads communicate safely?

This is one of the most important parts of the exercise.

Both threads use the same shared structure called `state`.

A shared structure is simply a group of variables stored in memory that more than one thread can access.

The relevant fields are:

| Field | Simple meaning |
|---|---|
| `lock` | The mutex key that protects the shared information. |
| `changed` | The condition-variable bell used to notify the supervisor. |
| `running` | Tells both workers whether the simulation should continue. |
| `sequence` | The latest published sample number. |
| `value` | The latest generated confidence value. |
| `fault` | The latest simulated fault flag. |
| `alarm` | The latest classification made by the supervisor. |
| `samples` | Number of samples published by acquisition. |
| `alarms` | Number of HIGH classifications counted by the supervisor. |

### Mutex: the shared-notebook key

Without a mutex, one thread could update a group of related values while the other thread reads them halfway through the update.

The mutex makes the protected update/read operation a controlled section. A thread locks before accessing the protected state and unlocks after it has finished.

### Condition variable: the notification bell

The condition variable lets the supervisor sleep while there is no new sample.

The producer signals it after publishing new information. The supervisor wakes up and checks whether the sequence has changed.

The condition variable does not store a history of all samples. It is a notification mechanism, not a data queue.

---

## 8. An important limitation: this is a latest-sample mailbox, not a queue

This detail matters when understanding the output.

The shared state stores only one current value:

```c
state.value = sample;
state.fault = injected_fault;
state.sequence++;
```

There is no array, ring buffer, linked list, or FIFO queue containing every sample.

Imagine the acquisition thread publishes:

- Sequence 10.
- Sequence 11.
- Sequence 12.

If the supervisor has not yet copied sequence 10 before the newer values are published, the shared slot may contain sequence 12 when the supervisor wakes up. It can then examine sequence 12 without printing 10 and 11.

That is why the printed sequence numbers are not guaranteed to be consecutive.

The condition variable does not preserve every notification as a separate stored event. The sequence number and shared state tell the supervisor what the latest publication is.

For a learning demonstration, this illustrates how producer and consumer threads can share the latest value. For a real system that must evaluate every measurement, a properly designed bounded queue or ring buffer with overflow handling would be more appropriate.

---

## 9. How does the program stop?

The main thread does not terminate the process abruptly. It follows an orderly shutdown sequence.

### Step 9.1 — The main thread waits for the requested time

After starting both workers, the main thread calls:

```c
sleep_ms((long)duration * 1000L);
```

For a 15-second run, it requests a 15,000 millisecond sleep.

During that period, the two worker threads continue operating.

### Step 9.2 — The main thread changes the running flag

When the wait finishes, the main thread locks the shared state and executes:

```c
state.running = 0;
```

This is the program's shared stop instruction.

The acquisition worker checks this flag before publishing another sample. Once it sees zero, it exits.

### Step 9.3 — The main thread broadcasts the condition variable

The code calls:

```c
pthread_cond_broadcast(&state.changed);
```

Why is this needed?

The supervisor might be sleeping inside `pthread_cond_wait()` because it is waiting for a new sample.

If the main thread only changes `running` to zero but never wakes the supervisor, the supervisor could remain asleep waiting for a condition that will never arrive.

The broadcast wakes threads waiting on that condition variable so they can check the shared stop flag and exit.

### Step 9.4 — The main thread joins both workers

The main thread calls:

```c
pthread_join(acquisition_thread, NULL);
pthread_join(supervisor_thread, NULL);
```

A simple way to understand `pthread_join()` is:

> Do not finish the main program until this worker thread has finished its work and exited.

The main thread waits for the acquisition thread and the supervisor thread to end.

This prevents the main function from returning while the worker threads are still running.

### Step 9.5 — The program prints its final summary

After the joins, the main thread locks the shared state, prints the final counters and values, unlocks the mutex, and returns `EXIT_SUCCESS`.

The completion message means that the software simulation reached its normal end path. It does not certify that an automotive control function is safe or that a real-time deadline was met.

---

## 10. Understanding the final summary correctly

The source prints these fields:

| Printed field | What the source actually reports |
|---|---|
| `Problem statement` | The PS01 project label. |
| `Samples processed` | The value of `state.samples`, which the acquisition thread increments when it **publishes** a sample. The label says "processed", but the counter is actually a publication count. It is not a guarantee that the supervisor evaluated every published sample. |
| `High-priority events` | The number of HIGH classifications counted by the supervisor. It counts classifications that the supervisor actually evaluated. |
| `Last monitored value` | The latest value stored by the acquisition thread. |
| `Final alarm state` | The last classification stored by the supervisor. |
| `Execution status` | A message that the software simulation completed its normal path. |

Because this program uses a single latest-value slot, the acquisition counter can be greater than the number of lines printed by the supervisor.

There can also be a small shutdown timing difference: the acquisition thread may have published a value that the supervisor has not yet evaluated when the main thread requests shutdown. The final value is the latest published value, while the alarm state is the last classification made by the supervisor. Those two fields can therefore describe different moments.

Do not assume that:

- Every published sequence must appear as a terminal line.
- The number of output lines must equal `Samples processed`.
- The final alarm state is necessarily a classification of the latest published value.
- The alarm count is a count of physical sensor failures.

These are consequences of the actual synchronization and storage design.

---

## 11. What does the timing mean?

The source defines:

```c
#define SAMPLE_PERIOD_MS 200
```

This means that the acquisition thread requests a sleep of 200 milliseconds after each publication.

Since 1000 milliseconds equals one second:

```text
200 milliseconds = 0.2 seconds
1 second / 0.2 seconds = 5 nominal intervals per second
```

This is why the program is often described as having a nominal five-sample-per-second interval.

However, the actual time between publications is not guaranteed to be exactly 200 milliseconds. The thread performs work before sleeping, and the operating system decides when a sleeping thread runs again. Virtual-machine load, scheduling, mutex contention, and console activity can add delay.

The code uses `nanosleep()`, but it does not configure QNX scheduling priorities, use an absolute periodic timer, measure worst-case execution time, or check deadline misses.

Therefore, this program demonstrates periodic software activity; it does **not** prove deterministic or hard real-time performance.

---

## 12. Understanding the important C and POSIX functions

| Function or construct | Layman explanation |
|---|---|
| `main()` | The coordinator that starts and stops the program. |
| `parse_duration()` | Checks the requested runtime and rejects invalid values. |
| `next_random()` | Produces the next number in the pseudo-random sequence. |
| `random_value()` | Converts a generated integer into a score from 0.00 to 100.00. |
| `sleep_ms()` | Pauses the calling thread for a requested number of milliseconds. |
| `acquisition_task()` | Creates and publishes sample information. |
| `supervisor_task()` | Reads available sample information and classifies it. |
| `pthread_create()` | Starts a new thread. |
| `pthread_mutex_lock()` | Acquires the shared-state mutex. |
| `pthread_mutex_unlock()` | Releases the shared-state mutex. |
| `pthread_cond_wait()` | Waits for a condition-variable notification while correctly releasing and reacquiring the mutex. |
| `pthread_cond_signal()` | Wakes one thread waiting on the condition variable. |
| `pthread_cond_broadcast()` | Wakes all threads waiting on the condition variable. |
| `pthread_join()` | Waits for a worker thread to finish. |
| `nanosleep()` | Requests a time-based pause. |
| `strtol()` | Converts a text argument into an integer value. |
| `printf()` | Prints information to the terminal. |
| `fflush()` | Pushes buffered output to the terminal promptly. |
| `pthread_t` | Stores a thread identifier used by pthread functions. |
| `pthread_mutex_t` | The data type used for a mutex. |
| `pthread_cond_t` | The data type used for a condition variable. |
| `struct timespec` | Stores a time interval as seconds and nanoseconds. |

## 13. What happens if thread creation fails?

The source checks the return value from both calls to `pthread_create()`.

- If the acquisition thread cannot be created, the program prints an error and exits with failure.
- If the acquisition thread starts but the supervisor thread cannot be created, the program sets the running flag to zero, broadcasts the condition variable, joins the acquisition thread, prints an error, and exits with failure.

The source also checks the return values from the two `pthread_join()` calls and prints an error if a join operation fails.

This is basic error handling for thread creation and joining. It is not a complete fault-tolerant or safety-certified recovery design.

## 14. How to compile and run it in QNX Momentics / QNX SDP

The source is intended for a QNX Neutrino x86_64 environment with the QNX compiler toolchain configured.

From a QNX SDP terminal in the repository folder:

```sh
qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -O2 -pthread "Advanced ADAS Sensor Fusion Controller.c" -o PS01
```

What the main compiler options mean:

| Option | Meaning |
|---|---|
| `qcc` | QNX compiler driver. |
| `-Vgcc_ntox86_64` | Selects the GCC-based QNX x86_64 target variant. |
| `-std=c11` | Compiles using the C11 language standard. |
| `-Wall -Wextra` | Enables groups of compiler warnings. |
| `-Werror` | Treats warnings as errors. |
| `-O2` | Enables optimization. |
| `-pthread` | Enables the appropriate POSIX thread compilation/linking support. |
| `-o PS01` | Names the output executable `PS01`. |

Run with the default duration:

```sh
./PS01
```

Run for 30 seconds:

```sh
./PS01 30
```

The source filename contains spaces, so keep it inside quotation marks in the compile command.

This guide describes the source and expected build procedure. It does not claim that compilation or runtime testing has been performed on your specific QNX installation.

## 15. What this exercise teaches — and what is still missing for real sensor fusion

### Concepts this source demonstrates

- How a main thread creates two worker threads.
- How one thread produces information and another consumes it.
- How a mutex protects shared variables.
- How a condition variable allows a worker to wait efficiently.
- How a sequence number helps identify new data.
- How a simple threshold rule converts a value into HIGH or NORMAL.
- How a program can request an orderly shutdown and wait for its threads.

### What a fuller ADAS sensor-fusion implementation would need

A real multi-sensor implementation would require additional engineering that is absent from this source:

1. **Separate input acquisition:** camera detections, IMU measurements, and range measurements would each need their own defined data structures and acquisition path.
2. **Units and meaning:** every input would need an explicit unit, coordinate frame, timestamp, validity range, and calibration definition.
3. **Time alignment:** measurements collected at different times would need to be synchronized or aligned before being combined.
4. **Fusion method:** the program would need a specified and validated method, such as a weighted estimator or a suitable filtering algorithm. The current source has no such estimator.
5. **Sensor-health monitoring:** fault detection would need to examine real input validity, timeouts, plausibility, and communication status. The current fault flag is randomly injected.
6. **Collision-risk calculation:** the program would need a defined model for relative position, speed, trajectory, and risk. The current source has no time-to-collision or trajectory model.
7. **Real-time verification:** thread priorities, timing behavior, worst-case execution time, deadline monitoring, and overload handling would need to be designed and tested on the target QNX system.
8. **Safety engineering:** a real vehicle function would require system-level hazard analysis, verification, validation, and an appropriate safety process.

The present program is a useful starting exercise for learning QNX-compatible C and pthread synchronization. It should not be deployed in a real vehicle or used to control braking, steering, or any other safety-critical function.

---

## 16. Short glossary

**ADAS:** Advanced Driver Assistance Systems. Vehicle technologies intended to assist a driver.

**Acquisition:** Collecting or producing a new measurement.

**Sample:** One set of values captured or generated at one point in the repeated cycle.

**Sequence number:** A number that identifies the order in which samples are published.

**Thread:** An independent path of execution inside a process.

**Producer:** The thread that creates and publishes data.

**Consumer / supervisor:** The thread that reads available data and evaluates it.

**Shared state:** Memory that can be accessed by more than one thread.

**Mutex:** A lock that controls access to shared data.

**Condition variable:** A notification mechanism that lets a thread sleep until a condition may have changed.

**Threshold:** A boundary used to make a decision.

**Fault injection:** Deliberately generating a fault indication in software to exercise a decision path.

**Pseudo-random:** A generated sequence that looks random for a limited purpose but is produced by a deterministic mathematical process.

**Hard real-time:** A system property where correctness depends not only on producing the right result but also on meeting required timing deadlines. A requested sleep interval alone does not establish this property.

**Fusion:** Combining information from multiple sources using a defined method. The current source does not perform multi-sensor fusion.

