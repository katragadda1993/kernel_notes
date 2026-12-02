# Lesson 25 — SoundWire Architecture, Enumeration, Streams, Bandwidth Allocation, Bank Switching and Audio Integration

**Duration:** 90–120 minutes  
**Source baseline:** Linux v7.4-rc5, pinned links throughout  
**Track:** Audio silicon / SoC integration / driver lifecycle capstone

## Learning objectives

By the end of this lesson, you should be able to:

1. Explain the SoundWire two-wire, multi-drop bus and the Linux Manager/Master/Peripheral/Slave terminology.
2. Trace a peripheral from firmware description and hardware attachment through PID discovery, device-number assignment and driver binding.
3. Distinguish SoundWire control transactions from audio transport and from the SoC's memory-to-FIFO DMA path.
4. Configure a stream with manager and peripheral port runtimes and follow the Linux stream-state machine.
5. Explain how frame shape, sample rate, payload width, port channel masks and optional data lanes affect bandwidth allocation.
6. Explain why banked register programming and synchronized bank switching are used while streams are active.
7. Debug multi-link aggregation failures, stale lane assignments, bandwidth leaks, clock-stop/resume errors and silent audio.
8. Apply the bus-lock, message-lock, runtime-PM and callback-lifetime rules during suspend, recovery and driver removal.

## 1. Engineering motivation and documented history

MIPI SoundWire was ratified in 2015. The Linux driver documentation describes it as a two-pin multi-drop interface carrying payload data, control information and setup commands over clock and data. DDR signaling, clock scaling and optional multiple data lanes provide flexibility for audio-oriented systems.

The Linux v7.4-rc5 documentation describes up to eleven Slave interfaces on a bus. The common Linux header defines Data Port 0 separately from the audio data-port range; ports 1–14 are valid audio-port numbers in this baseline. Data Port 0 is used for Bulk Register Access/Bulk Payload Transport where supported. Do not infer that every peripheral implements every optional port or capability.

**Documented fact:** the MIPI specification uses “device” for a Manager or Peripheral interface. Linux follows the device model and uses a Linux device for each enumerated Peripheral/Slave. The Master controller driver implements hardware-specific bus operations; the SoundWire core owns common bus protocol and stream management.

**Engineering interpretation:** treat SoundWire as two related planes:
- **Control plane:** enumeration, register access, alerts, configuration, bank switching and power-state commands.
- **Audio transport plane:** scheduled samples carried by configured ports in the SoundWire frames.

The SoC memory-to-FIFO path is a separate integration layer. A SoundWire controller is not automatically a DMAengine PCM provider. Some platforms move samples through DSP/ALH/PDI paths; others connect a PCM/DMAengine path to a controller FIFO. Inspect the platform topology rather than assuming a universal data path.

## 2. Architecture and data flow

~~~text
                         Firmware: ACPI / Device Tree
                                      |
                                      v
SoC PCI/platform device --> SoundWire Master/Manager controller driver
                                      |
                       sdw_bus_master_add()
                                      |
                                      v
                         SoundWire bus core
                         /                \
                        v                  v
                Master device        Peripheral devices
                                     (Linux sdw_slave)
                                             |
                                             v
                                      sdw_driver probe()
                                             |
                                             v
                                      codec / SDCA driver

Control plane:
  Slave status / PING -> DEVID read -> device-number assignment
  sdw_read()/sdw_write() -> Master xfer_msg() -> two-wire control channel

Audio configuration:
  ASoC DAI startup/hw_params/prepare/trigger
       -> sdw_alloc_stream()
       -> sdw_stream_add_master()/sdw_stream_add_slave()
       -> sdw_prepare_stream()
       -> frame/port/transport computation
       -> inactive register bank programming
       -> synchronized bank switch
       -> channel prepare / enable

Audio sample path (platform-specific):
  ALSA PCM -> DMA / DSP / FIFO / PDI / ALH -> Master port
       -> SoundWire frame -> Peripheral port -> codec / amplifier / microphone
~~~

### 2.1 Master and Peripheral responsibilities

The Master/Manager controller owns the clock and schedules transfers. Linux represents its bus with struct sdw_bus and registers a Master device below the controller's parent device.

The Master driver supplies hardware callbacks through struct sdw_master_ops. These cover operations such as message transfer, ping/status handling and pre/post bank-switch coordination. Master port programming is abstracted through struct sdw_master_port_ops, including:
- dpn_set_port_params()
- dpn_set_port_transport_params()
- dpn_port_prep()
- dpn_port_enable_ch()

The SoundWire core handles standard protocol registers and common stream bookkeeping. The Master driver handles its own register map, port registers, clocking, synchronization and interrupt controller.

A Peripheral/Slave driver binds to an enumerated struct sdw_slave. The core handles standard MIPI-defined registers. The Peripheral driver handles implementation-defined registers and codec functionality, commonly through regmap. Its callbacks include property discovery, status updates, alert/interrupt handling, bus configuration and clock-stop coordination.

Pinned sources:
- [SoundWire subsystem summary](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/soundwire/summary.rst)
- [Master and Peripheral APIs](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/soundwire/sdw.h)
- [Master device creation](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/master.c)
- [Peripheral device creation and lifetime](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/slave.c)

## 3. Enumeration and driver binding

### 3.1 What identifies a Peripheral?

The SoundWire 1.x identification registers expose a 48-bit Device ID. Linux decodes manufacturer, part, class and unique-ID fields into struct sdw_slave_id. A device number is assigned for bus transactions; it is not the permanent hardware identity.

The firmware description supplies the expected Peripheral topology and identity. The Linux driver match table normally uses manufacturer, part and class/unique fields as supported by the device. Controller ID and link ID are part of the system topology because a Device ID is scoped to a link, not necessarily globally unique across all controllers.

### 3.2 Call path

The v7.4-rc5 path is:

1. The controller driver initializes struct sdw_bus, sets Master properties and ops, and calls sdw_bus_master_add().
2. The core creates a Linux Master device and discovers Peripheral descriptions from ACPI/Device Tree firmware nodes.
3. The controller reports Slave status changes. The Cadence path, for example, converts interrupt status/PING state into an array of enum sdw_slave_status and calls sdw_handle_slave_status().
4. When device number zero reports an attachment, the core reads the six DEVID registers from the enumeration address.
5. The core decodes the 48-bit ID, matches a firmware-described Peripheral, allocates a device number and programs it.
6. The Peripheral reports attachment on its assigned device number. The core initializes it, reads properties and exposes a Linux sdw_slave device.
7. The SoundWire bus driver matches the device ID table and calls the Peripheral driver's probe callback.

The core also exposes an unmatched Peripheral in sysfs for diagnosis when it can identify the device but has no matching firmware description. A visible but unbound device is therefore different from a device that never answered enumeration.

Pinned implementation:
- [Bus initialization and enumeration](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/bus.c)
- [Peripheral registration and release](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/slave.c)
- [Cadence status-to-core path](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/cadence_master.c)
- [Public ID and property structures](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/soundwire/sdw.h)

### 3.3 Enumeration debug checklist

If a Peripheral is missing:
- Confirm controller probe, clocks, reset, pinmux and link power-up.
- Confirm the controller reports ATTACHED/ALERT/UNATTACHED states and that its IRQ is serviced while the required clock is running.
- Inspect PING status and the six DEVID bytes; decode the 48-bit value carefully.
- Compare manufacturer/part/class/unique ID with ACPI/DT and the sdw_device_id table.
- Confirm device-number allocation, re-enumeration and completion signaling.
- Inspect Peripheral property reads, initialization completion and probe errors.
- Distinguish a bus-level NACK/timeout from a driver-match failure.

Do not invent proprietary identity fields or infer a silicon revision from a marketing name. Use the ACPI/DT tables and the device's actual identification registers.

## 4. Stream configuration and lifecycle

The public stream configuration in v7.4-rc5 is struct sdw_stream_config:
- frame_rate: sample/frame rate in Hz
- ch_count: channel count
- bps: bits per audio sample
- direction: data direction
- type: PCM, PDM or BPT

Each Master and Peripheral contributes a port configuration: port number and channel mask. A stream runtime owns the aggregate state and links Master/Peripheral runtimes to that stream.

The core exposes the following APIs in this baseline:

~~~c
struct sdw_stream_runtime *sdw_alloc_stream(
        const char *stream_name, enum sdw_stream_type type);

int sdw_stream_add_master(struct sdw_bus *bus,
        struct sdw_stream_config *stream_config,
        const struct sdw_port_config *port_config,
        unsigned int num_ports,
        struct sdw_stream_runtime *stream);

int sdw_stream_add_slave(struct sdw_slave *slave,
        struct sdw_stream_config *stream_config,
        const struct sdw_port_config *port_config,
        unsigned int num_ports,
        struct sdw_stream_runtime *stream);

int sdw_prepare_stream(struct sdw_stream_runtime *stream);
int sdw_enable_stream(struct sdw_stream_runtime *stream);
int sdw_disable_stream(struct sdw_stream_runtime *stream);
int sdw_deprepare_stream(struct sdw_stream_runtime *stream);

int sdw_stream_remove_master(struct sdw_bus *bus,
        struct sdw_stream_runtime *stream);
int sdw_stream_remove_slave(struct sdw_slave *slave,
        struct sdw_stream_runtime *stream);
void sdw_shutdown_stream(void *sdw_substream);
void sdw_release_stream(struct sdw_stream_runtime *stream);
~~~

The API signatures above are pinned to the v7.4-rc5 header; older examples may show an earlier port-configuration structure or argument list.

### 4.1 State machine

~~~text
ALLOCATED
    |
    v
CONFIGURED  -- add Master/Peripheral runtime and ports
    |
    v
PREPARED    -- compute bus/port/transport parameters, program alternate bank,
    |            switch banks, execute port ChannelPrepare
    v
ENABLED     -- enable channel(s) in alternate bank and switch
    |
    v
DISABLED    -- disable channel(s), update alternate bank and switch
    |
    v
DEPREPARED  -- deprepare ports and release the stream's bandwidth reservation
    |
    v
RELEASED    -- remove Master/Peripheral runtimes and stream allocation
~~~

Important legal transitions in v7.4-rc5:
- sdw_prepare_stream() accepts CONFIGURED, DEPREPARED or DISABLED; an already PREPARED stream is treated as success.
- sdw_enable_stream() accepts PREPARED or DISABLED.
- sdw_disable_stream() accepts ENABLED.
- sdw_deprepare_stream() accepts PREPARED or DISABLED.
- Master/Peripheral runtime removal releases their port/runtime allocations. The stream reaches RELEASED when its Master runtime list becomes empty.

ALSA/ASoC does not have one universal “deprepare” callback. A DAI implementation maps SoundWire states to ASoC operations according to pause support and its stream model. Read the controller and codec DAI implementation; do not assume every driver calls the same API from the same callback.

### 4.2 ASoC integration example

The Intel SoundWire DAI in v7.4-rc5 demonstrates the integration:
- intel_hw_params() allocates a PDI, configures SHIM/ALH/Cadence state, sends the stream parameters to the DSP integration callback, builds sdw_stream_config and calls sdw_stream_add_master().
- intel_prepare() restores SHIM/ALH/Cadence and DSP stream configuration after a system-resume path when the runtime was marked suspended.
- intel_hw_free() calls sdw_stream_remove_master() and releases the associated DSP/ALH stream resource.

The important separation is:
- SoundWire core owns bus/stream/port configuration and bus locks.
- Controller driver owns hardware-specific Master port programming and bank-switch synchronization.
- ASoC DAI/card glue owns the mapping between PCM lifecycle and SoundWire stream lifecycle.
- DSP/firmware integration owns its explicitly allocated PDI/ALH/IPC resources.
- PCM/DMAengine owns system-memory ring and DMA callback lifetime where that platform uses a DMA-backed PCM path.

Pinned example: [Intel SoundWire DAI integration](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/intel.c).

## 5. Frame shape, bandwidth and port allocation

### 5.1 Do not use a single “bus Mbps” number

For one PCM stream, raw sample payload is:

~~~text
payload_bits_per_second = sample_rate * channel_count * bits_per_sample
~~~

Examples:
- 48 kHz × 2 × 24 bits = 2.304 Mbit/s raw payload.
- 96 kHz × 8 × 32 bits = 24.576 Mbit/s raw payload.

These are payload arithmetic examples, not a guarantee that a particular bus configuration can carry the stream. Actual feasibility depends on the Master/Peripheral capabilities, frame shape, control-column reservation, transport parameters, port channel masks, lane topology, clock gear and all other active streams.

SoundWire frames have row/column shape. The Linux header defines a maximum of 23 usable rows, up to 8 columns and a 48-bit frame-control quantity. Column 0 is reserved for control on lane 0. Data Port 0 is a separate bulk-control path where supported.

### 5.2 What the generic allocator actually computes

The v7.4-rc5 generic allocator:
1. Accumulates stream payload bandwidth in bus parameters.
2. Selects a supported clock frequency/gear, subject to Peripheral clock-scaling capabilities.
3. Selects a frame row/column shape from the Master-supported values.
4. Groups streams by sample rate and lane.
5. Computes the number of columns required for each group.
6. Computes per-port transport parameters such as sample interval, block offset and HSTART/HSTOP.
7. Programs the Master and Peripheral ports through their callbacks.

Relevant observed code:
- bus clock/shape selection checks whether the double-rate frequency can carry the accumulated payload with the control-column reservation.
- full_bw is derived from curr_dr_freq / stream_rate.
- hwidth is calculated with a rounded-up division of frame columns times per-frame payload bits by full_bw.
- lane 0 reserves the control column; additional lanes do not use lane 0's control-column reservation.
- multi-lane assignment is allowed only when the Peripheral lane map supports the Manager lane and that lane connects to all Peripherals in the stream.

This is why “sum of sample payloads is less than the advertised clock rate” is not a sufficient admission test. The allocator must fit the streams into frame columns and ports while respecting the actual lane connectivity and existing streams.

One additional v7.4-rc5 guard is easy to miss: `_sdw_prepare_stream()` checks whether the Master maximum clock frequency is divisible by the stream sample rate. If not, it reports “Async mode not supported” and returns `-EINVAL`. Do not assume arbitrary asynchronous sample-rate relationships are supported just because the controller advertises a high maximum clock. Check the actual Master/Peripheral capability and the controller-specific compute-parameters callback.

Pinned implementation: [generic_bandwidth_allocation.c](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/generic_bandwidth_allocation.c).

### 5.3 Practical bandwidth-debug sequence

When one stream works but a second stream fails:
- Record each stream's rate, channels, bps, direction, port numbers and channel masks.
- Calculate raw payload bits/s for every stream.
- Read Master-supported clock frequencies/gears, default row/column/frame rate and dynamic-frame support.
- Read each Peripheral's port word/channel/lane capabilities and lane map.
- Determine which streams share a lane and which use separate lanes.
- Inspect computed row, column, HSTART, HSTOP, sample interval, block offset and port lane.
- Confirm the selected clock is supported by every active Peripheral.
- Inspect the return from compute_params/port programming and the bank-switch completion status.
- Compare the first stream's allocation before and after the second stream's failed prepare.

Do not silently force a higher clock or lane number to make a test pass. The bus/Peripheral capability intersection and electrical connectivity must support it.

## 6. Banked registers and synchronized bank switching

The SoundWire core initializes the current bank to BANK0 and the next bank to BANK1 after reset. Many port/transport settings are banked. The core programs the inactive bank so already-running streams continue using the current bank while the next configuration is prepared.

The high-level prepare path is:
1. Recompute bus bandwidth, frame shape and port/transport parameters.
2. Program bus and port configuration into the alternate bank.
3. Re-enable the already active streams in that alternate bank so they are not disrupted by the new configuration.
4. Call the Master pre-bank-switch hook.
5. Issue the bank-switch command.
6. Call post-bank-switch hooks and wait for the expected bank state.
7. Prepare the new stream's channels.

The enable path programs the alternate bank with the new channel-enable state, then switches. The disable path clears the channel-enable state in the alternate bank, switches, and ensures the previous bank is also disabled. The core tracks curr_bank and next_bank; next_bank is the opposite of curr_bank.

For multi-link systems, the core can defer the actual synchronized switch to the Master post_bank_switch callback. The Intel implementation uses shared SHIM synchronization registers and a SYNCGO operation to coordinate multiple links. The exact lock scope matters because the SHIM is shared by links.

Pinned implementation:
- [stream state and bank-switch orchestration](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/stream.c)
- [Intel SHIM and multi-link synchronization](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/intel.c)
- [Cadence Master register programming](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/cadence_master.c)

**Recovery warning:** the SoundWire error-handling documentation notes that an error during the final BankSwitch command is difficult to backtrack from. A global reset/re-enumeration may be safer than assuming all Masters and Peripherals are on the same bank. Do not overwrite software bank state with a stale snapshot if hardware may already have switched.

## 7. Multi-link aggregation and transaction rollback

A stream can involve more than one Master/link when the platform supports multi-link operation. The core locks bus instances in a defined order and coordinates bank switching. Each link has its own bus parameters and lane accounting.

A failed prepare on a later link must not leave bandwidth reserved on an earlier successful link. It must also not change an already-running stream's lane assignment.

The November 12, 2026 v3 review series (not merged in v7.4-rc5) is a concrete source-archeology example. It proposes:
- moving lane_used_bandwidth into the snapshotted bus-parameter structure;
- passing prepare/deprepare context to compute_params();
- selecting the runtime for the stream being prepared instead of an already-running runtime;
- including a DEPREPARED stream when it is prepared again;
- snapshotting every link's parameters before modifying any link;
- restoring all software reservations and clearing stale lane assignments on failure;
- preserving curr_bank/next_bank because a hardware bank may already have switched.

This is a classic multi-resource transaction problem. The companion lab models the key invariant: rollback every software reservation, but preserve bank state already observed as having changed in hardware.

## 8. Locking, IRQ context and lifetime

The v7.4-rc5 SoundWire locking document describes two central bus locks:
- bus_lock serializes Slave add/remove/status changes, stream prepare/enable/disable/deprepare and stream-data access for one bus;
- msg_lock serializes control messages on that bus.

Multi-link bank switching may hold message locks across multiple Master operations. The Intel controller also has a shared SHIM lock for registers shared by links. Keep these lock domains distinct and document the order; do not acquire a shared SHIM mutex from hard IRQ context.

Peripheral interrupt callbacks are invoked in thread context. The controller's hard IRQ should acknowledge/mask/record status and schedule the required threaded or workqueue processing. A callback may perform sleepable register/regmap operations, but it still needs a valid device/runtime-PM state and must not race remove.

Teardown rules:
1. Stop new ASoC triggers and stream submissions.
2. Disable/deprepare the stream and confirm bank/port state as required.
3. Remove Master/Peripheral runtimes and release bandwidth/port ownership.
4. Drain controller IRQ, deferred messages, alerts and work.
5. Ensure no callback or worker can dereference the Slave/Master context.
6. Release DSP PDI/ALH/firmware resources in the documented ownership order.
7. Drop runtime-PM, clock, reset and regulator references only after register access is finished.
8. Unregister child Peripheral devices before destroying the bus/Master context.

Never free a stream, port runtime or driver-private object while a controller completion, IBI/alert callback or deferred message can still reference it.

Pinned locking/error docs:
- [SoundWire locking](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/soundwire/locking.rst)
- [SoundWire error handling](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/soundwire/error_handling.rst)
- [SoundWire stream state documentation](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/soundwire/stream.rst)

## 9. Error handling and failure modes

The upstream error-handling document distinguishes:
- bus clash/parity errors: low-level errors can be detected, but a clash does not necessarily identify which Peripheral caused it; repeated clashes during audio may indicate a stream/slot allocation or electrical-direction issue;
- command status: ACK, NAK, ignored/no response and timeout have different meanings;
- channel-prepare and clock-stop timeouts: return errors such as -ETIMEDOUT; they may indicate a faulty Peripheral or an incorrect timeout/capability description;
- bank-switch failure: global reconfiguration may be impossible to roll back safely.

Common driver mistakes:
- treating a dynamic device number as the Peripheral's permanent identity;
- assuming every Peripheral supports every port, word length, clock gear or lane;
- counting significant bits as if they were always physical sample-container width;
- assuming raw aggregate payload is the complete bandwidth-admission test;
- using a stale lane assignment after failed prepare/deprepare;
- restoring a software snapshot that contradicts the bank already active in hardware;
- failing to re-enable/synchronize controller IRQs around clock gating;
- holding bus/message locks across unrelated firmware waits;
- freeing controller state before child devices and callbacks are drained;
- treating a successful ALSA START as proof that the codec analog route and DSP firmware are ready.

## 10. Debugging scenarios

### Scenario A — Peripheral enumerates but codec driver does not bind
Decode the 48-bit DEVID, compare firmware node identity and sdw_device_id match fields, inspect enumeration_complete/initialization_complete, then check driver probe and regmap initialization. Do not debug BCLK/SDATA before proving enumeration and binding.

### Scenario B — First stream works; second stream fails with -EINVAL
Compare the aggregate payload, supported clock gears/frequencies, row/column selection, port channel masks, transport HSTART/HSTOP and lane connectivity. Determine whether the failing path is clock divisibility, generic allocation, Master port programming, Peripheral port programming or bank switch.

### Scenario C — Repeated prepare/stop gradually reduces available bandwidth
Inspect lane_used_bandwidth, bus->params.bandwidth, every port runtime's lane and the state transitions. Inject a failure on the second link after the first link has been prepared. Confirm all software reservations are restored and bank state remains consistent with hardware. Compare with the [multi-link rollback review series](https://lore-kernel.gnuweeb.org/lkml/20261112141905.1372770-1-yung-chuan.liao@linux.intel.com/T/).

### Scenario D — Audio is silent or one speaker side disappears after resume
Inspect clock-stop completion, controller hclk, IRQ status clearing, Peripheral attached status, bank state, port enable and DSP/ALH/PDI readiness. The merged Qualcomm fix discussed below is a useful example of an IRQ/clock-gating race.

### Scenario E — Audio works on one link but resume becomes slower or flaky with two links
Trace each link's manager and Peripheral resume callbacks, shared SHIM register access, SYNC arm/SYNCGO ordering, msg_lock serialization and device links. Do not enable asynchronous PM solely because one test machine showed lower resume latency; inspect cross-link ordering and Peripheral control-channel serialization.

## 11. Hands-on lab

The companion lab is a deterministic userspace model of selected SoundWire invariants. It is not a wire-level simulator, controller driver or MIPI conformance test.

[Open the lab README](lesson-25-soundwire-lab/README.md).

Build and run:

~~~sh
make clean all check
make sanitize
gcc -O0 -Wall -Wextra -Werror -pedantic -std=c11 \
    -fanalyzer -c soundwire_model.c -o soundwire_model.analyzer.o
~~~

The model covers:
- 48 kHz × 2 × 24-bit payload calculation;
- lane 0 and secondary-lane selection;
- multi-link later-link capacity failure;
- multi-link later-link programming failure;
- complete software bandwidth rollback;
- preservation of per-link current/next bank state;
- clearing new lane assignments on failed prepare;
- successful multi-link prepare/deprepare;
- aggregate reservation by concurrent streams;
- overbooking rejection;
- invalid state-transition rejection;
- overflow detection.

Expected final summary:

~~~text
SUMMARY: 14 checks, 0 failure(s)
~~~

The actual compiler/sanitizer/static-analysis results are recorded in the lab validation log. Do not reinterpret the model as proof that any physical Master/Peripheral or DSP behaves the same way.

## 12. Exercises

### Beginner
1. Draw the Master, two Peripherals, control path and audio data path for a stereo codec plus microphone array.
2. Decode a sample 48-bit Device ID into the fields used by Linux and identify the matching driver-table entry.
3. Write a table mapping each SoundWire stream state to the closest ASoC lifecycle operation, marking implementation-specific mappings.

### Intermediate
4. For 48 kHz stereo 24-bit and 96 kHz stereo 32-bit streams, calculate raw payload and explain why this is not sufficient to admit the stream.
5. Given a frame row/column, clock frequency and channel mask, trace how the generic allocator computes groups, full_bw, hwidth and HSTART/HSTOP.
6. Trace the exact Master callbacks invoked during prepare, enable and bank switch for one controller implementation.

### Advanced
7. Add a third link to the lab and inject failure on each link. Prove software reservations and lane assignments are restored for every failure point while bank state is not blindly rewound.
8. Design a lock-order table for bus_lock, msg_lock, controller SHIM lock, Peripheral sdw_dev_lock, DSP IPC mutex and runtime-PM references. Identify any callback that must not be invoked while a conflicting lock is held.
9. Build a KUnit plan for bandwidth allocator rollback, stream state transitions and bank-switch failure. Include KASAN/KCSAN/lockdep and physical bus-capture validation.
10. Write a senior/staff root-cause report for a multi-link audio stream that fails after a DSP restart: separate enumeration, DAI/PDI allocation, DSP IPC, frame allocation, bank switching, DMA/PCM and analog-route evidence.

## 13. References — exact v7.4-rc5 source baseline

- [SoundWire subsystem summary](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/soundwire/summary.rst)
- [Stream state and ASoC mapping](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/soundwire/stream.rst)
- [Locking](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/soundwire/locking.rst)
- [Error handling](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/soundwire/error_handling.rst)
- [Bulk Register Access](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/driver-api/soundwire/bra.rst)
- [Public SoundWire API and structures](https://github.com/torvalds/linux/blob/v7.4-rc5/include/linux/soundwire/sdw.h)
- [Bus and enumeration](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/bus.c)
- [Stream lifecycle and bank switching](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/stream.c)
- [Generic bandwidth allocation](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/generic_bandwidth_allocation.c)
- [Intel Master and ASoC DAI integration](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/intel.c)
- [Cadence Master controller](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/cadence_master.c)
- [Intel multi-link controller initialization](https://github.com/torvalds/linux/blob/v7.4-rc5/drivers/soundwire/intel_init.c)
- [MIPI Alliance SoundWire overview](https://www.mipi.org/specifications/soundwire)

---

## Source archaeology and upstream status at lesson publication

**Merged mainline baseline:** [SoundWire Qualcomm clock-gating fix 6c067677](https://github.com/torvalds/linux/commit/6c067677192f054bbfa815caf04f536bb8dcdee2), included by [merge 81403a0a](https://github.com/torvalds/linux/commit/81403a0a7d70893ca5073aad48ae0c8508ac6c1a). The change disables the controller interrupt before gating hclk during runtime suspend and re-enables it after the clock is restored. The commit message explains that the IRQ thread could still clear status/observe CLK_STOP_FINISHED while the clock was being removed; subsequent clock-stop exit could then fail with bus-clash/parity/AUTO_ENUM_FAILED symptoms and leave one speaker side detached until reboot. This is a merged v7.4-rc5 baseline fix, not a new merge after the prior checkpoint.

**Proposed/review — multi-link bandwidth rollback:** [November 12 v3 series](https://lore-kernel.gnuweeb.org/lkml/20261112141905.1372770-1-yung-chuan.liao@linux.intel.com/T/). The series documents a real software-state inconsistency: a later-link prepare failure can leak earlier-link bandwidth; lane assignment may be made against an already-running runtime; a re-prepare from DEPREPARED can be omitted from allocator grouping; and curr_bank/next_bank must be preserved if hardware may already have switched. The thread includes a Tested-by for 40 multi-link start/stop cycles and pcm-test 24/0 on a Dell Latitude 9420, but the exact aggregation failure was not hit. This remains proposed/review in this checkpoint and is not functionality in the v7.4-rc5 baseline.

**Proposed/review — asynchronous system resume:** [November 27 series](https://lore-kernel.gnuweeb.org/linux-sound/20261127150101.48880-1-pmenzel@molgen.mpg.de/). On one Dell XPS 9315, the author reported a callback span reduction from 28.9 ms to 17.1 ms across five measured s2idle cycles. Maintainer review then identified a potential cross-link SYNC arm/SYNCGO race and questioned parallel Peripheral resume because SoundWire control messages are serialized by msg_lock and BPT firmware transfer may be more efficient when serialized. Keep this proposal separate from merged behavior; see [review analysis](https://lore-kernel.gnuweeb.org/linux-sound/04ea4610-91ba-48ad-8b70-37d2fcc81df1@opensource.cirrus.com/) and [maintainer follow-up](https://lore-kernel.gnuweeb.org/linux-sound/61ee2317-bbf0-42cd-a43c-b1374cb69c25@linux.dev/).

**Maintainer tree queue, not mainline:** Mark Brown applied the SDCA SoundWire port-constraint series to sound.git for-7.5. The change intersects SDCA DAI constraints with the selected SoundWire port's capabilities. It was not confirmed in the mainline v7.4-rc5 baseline or individually inspected in linux-next.

**Source archaeology limits:** this lesson used pinned source files, repository-scoped commit searches, merge messages and lore review threads. The connected GitHub interface does not expose line-level git blame in this workflow; no line-level blame run is claimed. No proprietary hardware history is inferred.
