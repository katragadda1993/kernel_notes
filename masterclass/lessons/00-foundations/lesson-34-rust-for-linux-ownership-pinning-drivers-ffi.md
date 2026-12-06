# Lesson 34 — Rust for Linux: ownership, pinning, FFI, synchronization and driver engineering

**Teaching baseline:** Linux **v7.4-rc5**. Always use the abstractions and compiler requirements from the exact tree being built; Rust-for-Linux APIs evolve.  
**Level:** beginner → advanced · **Suggested duration:** 60 minutes  
**Track:** Foundations, driver engineering, kernel architecture, reliability and upstream contribution  
**Prerequisites:** Lessons 3, 5–8, 14, 18, 20 and 33; basic C pointers, structs, callbacks, locking and DMA concepts.

> This lesson explains Rust as an additional kernel implementation language, not a replacement mandate. Rust does not make hardware, DMA, concurrency or lifecycle contracts automatically safe. The abstraction layer and its invariants still need review.

## 1. Learning objectives and timed plan

By the end, you should be able to:
- Explain the bindings → abstractions → leaf-driver layering and why leaf drivers should avoid raw generated bindings.
- Map Rust ownership, borrowing, `Drop`, `Result`, `Pin`, lifetimes and `unsafe` to kernel lifetime/concurrency problems.
- Trace module initialization, probe/remove, IRQ/work and DMA ownership conceptually.
- Recognize when a C API needs a reviewed Rust abstraction before a driver can safely use it.
- Build a minimal in-tree Rust sample and reason about configuration/toolchain constraints.
- Design a safe mixed C/Rust subsystem without pretending that language boundaries remove hardware races.

| Time | Topic |
|---|---|
| 0–5 min | Motivation, history, kernel Rust architecture |
| 5–15 min | Ownership, borrowing, RAII, errors and FFI |
| 15–25 min | Pinning, self-references, callbacks and asynchronous lifetime |
| 25–35 min | Driver model, resources, IRQ/work, DMA and C interoperability |
| 35–45 min | Build/lab, source walkthrough and validation |
| 45–55 min | Failure-first design challenges and trade-offs |
| 55–60 min | Exercises, interview checkpoints and recap |

## 2. Why Rust entered the kernel

C remains central to Linux because of its portability, mature ecosystem, direct hardware interfaces and large body of reviewed code. It also permits broad classes of memory-safety errors: use-after-free, double-free, out-of-bounds access, invalid aliasing and data races.

Rust's value proposition is narrower and more practical than “memory-safe kernel”:
- Ownership can encode who is responsible for releasing an object.
- Borrowing can restrict aliasing and mutable access.
- RAII-style guards can tie locks/resources to lexical lifetimes.
- `Result` makes error propagation explicit.
- Types can represent states and capabilities that should not be interchangeable.
- `unsafe` provides an explicit boundary where a human must uphold contracts the compiler cannot prove.

**Historical framing:** Rust-for-Linux development began as an effort to bring a second language into the kernel while preserving kernel conventions and C interoperability. Rust support and APIs have evolved over multiple releases; do not infer support status from old articles or external tutorials. This lesson pins examples to v7.4-rc5 source and documentation. Check the target tree's `Documentation/rust/`, `rust/`, `samples/rust/` and `rustavailable` result before coding.

## 3. Architecture: bindings are not the driver API

```mermaid
flowchart TD
  A[Subsystem C headers and kernel internals] --> B[bindgen-generated Rust bindings]
  A --> C[Small C helpers for macros/inlines]
  B --> D[rust/kernel abstractions]
  C --> D
  D --> E[Safe or safe-by-contract Rust APIs]
  E --> F[Leaf Rust driver/module]
  F <--> G[Existing C subsystems and callbacks]
  G --> H[Hardware, firmware, DMA and interrupts]
```

Three layers have different responsibilities:

1. **Bindings** declare C symbols and layouts for Rust. They are mechanically generated where possible. They do not prove that a call is safe.
2. **Abstractions** wrap C behavior with Rust ownership, lifetimes, error types and documented safety invariants. This is where unsafe operations should be encapsulated and reviewed.
3. **Leaf modules/drivers** should use subsystem abstractions rather than directly depending on raw generated bindings. If an abstraction is missing, the right engineering task may be to design and upstream that abstraction first.

A sound abstraction must establish its contract for *all* safe callers. A safe wrapper around a C function is unsound if it assumes a device remains bound after remove, if a pointer can be freed by another path, or if the C API requires locking that the wrapper does not enforce.

## 4. Ownership and borrowing in kernel terms

`T` owns a value; moving it transfers ownership. `&T` is a shared borrow and `&mut T` is an exclusive borrow under Rust's aliasing model. A borrow's lifetime constrains how long the reference may be used.

| Rust concept | Kernel engineering interpretation |
|---|---|
| Move | Transfer ownership of an allocated object/resource wrapper |
| `Drop` | Deterministic cleanup when the owning value is destroyed |
| `Result<T, E>` | Explicit success/error path; no hidden errno convention |
| Shared reference | Read-only access under the abstraction's synchronization contract |
| Mutable reference | Exclusive access; not a substitute for a kernel lock across CPUs |
| Lifetime parameter | Compile-time relationship between object and reference validity |
| `unsafe` | Caller/implementer must uphold an explicit safety invariant |

Important caveat: Rust's compile-time aliasing rules do not magically serialize an IRQ handler, workqueue callback and process-context method. Shared state accessed from multiple execution contexts still needs kernel synchronization, and the abstraction must encode or document that synchronization correctly.

### Error unwinding

Use fallible constructors and return errors immediately. If probe allocates a buffer, maps registers, enables a clock and then fails to request an IRQ, every prior resource must be released exactly once. RAII can simplify this *only if* each wrapper's Drop implementation is valid in the current context and resources are released in a safe order.

Never assume Drop may sleep or run in arbitrary context. Kernel abstractions define their own constraints; inspect them. A destructor that can sleep is not appropriate if the object may be dropped in atomic context.

## 5. Pinning: stable address is a real hardware/software contract

Rust normally permits moving a value. Some kernel objects must not move after initialization:
- intrusive list nodes whose links point into the object;
- registered callbacks or waitqueue/timer structures with embedded addresses;
- self-referential state;
- objects whose C side retains a pointer to an embedded field.

`Pin<P>` promises that the pinned value will not be moved through that pinned pointer, subject to Rust's pinning contract. Pinning does **not** mean the object cannot be freed, mutated through permitted APIs, or concurrently accessed.

`PhantomPinned` prevents the type from automatically implementing `Unpin`. In-place initialization (the kernel's pin-init infrastructure) initializes a value at its final address rather than constructing it elsewhere and moving it after C has retained a pointer.

Conceptual example (illustrative; exact macros/types must match the pinned tree):

```rust
use core::marker::PhantomPinned;
use core::pin::Pin;

struct CallbackState {
    // Embedded state whose address may be retained by a registration.
    _not_unpin: PhantomPinned,
}

// A real driver must use the kernel's supported in-place initialization
// and callback-registration abstractions. Do not register a pointer to a
// movable stack/local object and assume Pin can repair it afterward.
fn explain_pinned_state(_state: Pin<&mut CallbackState>) {
    // Access is constrained by the pinning API.
}
```

### The crucial distinction

- **Pinning:** address stability.
- **Reference counting:** object lifetime across independent owners.
- **Locking/atomics:** concurrent access ordering and exclusion.
- **Device/firmware protocol:** when hardware has stopped using memory.
- **DMA API/IOMMU:** device-visible address mapping and cache ownership.

These solve different problems. A pinned DMA descriptor can still be freed too early if the device has not stopped DMA.

## 6. C interoperability and the unsafe boundary

C and Rust interoperate through ABI-compatible types, generated bindings, exported symbols and carefully designed wrappers. C callbacks may retain pointers, invoke them asynchronously or call from IRQ context. Every such boundary needs an explicit contract:

1. Who owns the object and who may free it?
2. Can C retain the pointer after the function returns?
3. Which contexts may invoke the callback?
4. What synchronization protects mutable state?
5. How is callback unregistration synchronized with in-flight calls?
6. Can the callback run after remove begins?
7. What is the error convention and who translates errno?
8. Does the C API require a stable address?

An `unsafe` block is not a waiver. It is a proof obligation. Document the exact invariant next to it. Keep unsafe code small and centralized.

## 7. Driver lifecycle and resource ownership

```mermaid
sequenceDiagram
  participant Bus as Bus core
  participant Rust as Rust driver
  participant HW as Device
  participant IRQ as IRQ/work callback
  Bus->>Rust: probe(Device)
  Rust->>HW: map resources, configure, request IRQ
  Rust-->>Bus: bound driver state
  HW->>IRQ: interrupt
  IRQ->>Rust: callback with valid state
  Bus->>Rust: remove()
  Rust->>HW: stop submissions and mask device IRQ
  Rust->>IRQ: synchronize/unregister callbacks and drain work
  Rust->>HW: prove DMA idle / reset as required
  Rust->>Bus: release mappings and state
```

The ordering is the engineering work. “Drop the state” is not a complete remove procedure.

For a DMA-capable audio/PCIe driver:
- Allocate/map with the correct device and DMA direction.
- Keep descriptor and buffer ownership until completion or a proven stop/reset boundary.
- Prevent new submissions before teardown.
- Mask device interrupt generation, then synchronize the Linux IRQ handler.
- Drain workqueues/tasklets/threaded handlers and firmware callbacks.
- Stop DMA and establish that the device can no longer access old mappings.
- Unmap/free only after the device contract says the memory is no longer in use.

Rust can encode ownership of the mapping object, but the abstraction must not drop it before hardware quiescence. A `Drop` implementation cannot infer that a PCIe endpoint has drained posted writes.

## 8. Synchronization and execution contexts

Kernel code runs in process context, threaded IRQ, hard IRQ, softirq, workqueue and other contexts. Rust APIs must reflect which operations may sleep. Do not hold a sleeping mutex in hard IRQ context. Do not assume a Rust mutex wrapper is legal in every callback merely because it compiles.

Review:
- lock acquisition context and lock ordering;
- IRQ-safe versus IRQ-unsafe locking;
- callback reentrancy;
- lock guard lifetime;
- poisoning policy (kernel mutexes generally do not use standard-library poisoning semantics);
- cancellation and callback drain;
- whether a destructor can sleep.

A safe abstraction should make illegal use difficult and document the remaining restrictions.

## 9. Build and source lab

### Lab A — inspect the exact Rust support in the target tree

Use a v7.4-rc5 source checkout:

```sh
git checkout v7.4-rc5
grep -n "CONFIG_RUST" lib/Kconfig
make LLVM=1 defconfig
make LLVM=1 rustavailable
```

The exact command availability and output depend on architecture, configuration and toolchain. The kernel's Quick Start guide lists Rust compiler, rust-src, bindgen, LLVM/Clang and related version requirements. Do not silently substitute the newest stable Rust toolchain if the kernel tree requires a specific supported version.

### Lab B — inspect the minimal in-tree Rust module

Read:
- `samples/rust/rust_minimal.rs`
- `samples/rust/Kconfig`
- `samples/rust/Makefile`
- `rust/kernel/module.rs`
- `Documentation/rust/quick-start.rst`

Trace the `module!` macro, module metadata, init function and error return. Build with the sample enabled using the documented kernel configuration and toolchain. Do not copy a module example from a different kernel release without checking API drift.

Expected conceptual result: a module can register metadata and execute its init path; successful compilation alone does not validate driver concurrency, hardware access or teardown.

### Lab C — design a C/Rust abstraction before writing a leaf driver

Choose a C subsystem function that your hypothetical driver needs. Write:
- the C ownership and locking contract;
- the raw binding signature;
- the Rust safe wrapper API;
- the error translation;
- the lifetime/pinning requirements;
- the callback unregister and teardown proof;
- tests for invalid state, partial failure and concurrent remove.

Do not expose a raw pointer as a “safe” Rust API unless its lifetime and aliasing are actually guaranteed.

## 10. Out-of-the-box engineering: failure-first design challenges

### Challenge 1 — callback races with remove

**Scenario:** A firmware mailbox callback arrives after remove has begun. The callback holds a pointer into driver state.

Possible designs:
- **A.** Reference-counted callback context plus explicit unregister-and-drain barrier.
- **B.** Bus/subsystem callback API whose lifetime is tied to a bound device context.

Trade-off: A is flexible but easy to get wrong; B can centralize safety but requires a correct subsystem abstraction. Pinning alone is insufficient: it prevents movement, not use-after-free.

### Challenge 2 — pinned DMA descriptor freed after timeout

**Scenario:** A timeout path drops the Rust owner, but the endpoint may still issue DMA.

Required proof: stop submissions, mask/synchronize completions, stop/reset device, establish DMA quiescence, then release mapping and memory. If hardware cannot prove idle, retain/quarantine memory or reset the containing function/device according to its documented contract. Never rely on Drop as a substitute for a hardware quiescence protocol.

### Challenge 3 — safe wrapper over an unsafe C API

**Scenario:** The C function accepts a pointer and stores it for later callbacks, but does not document when callbacks stop.

Do not write a safe wrapper that simply accepts `&mut T`. First clarify and improve the C API contract or add a subsystem-level registration object with explicit lifetime, synchronization and unregister semantics. A safe Rust facade cannot repair an underspecified C lifetime contract.

### Challenge 4 — should a mature C driver be rewritten?

Compare:
- **Incremental C maintenance:** lowest ecosystem risk, reuses subsystem APIs and maintainer expertise.
- **New Rust implementation:** can encode ownership invariants, but may need missing abstractions, duplicate-driver justification, maintainers and long-term support.

A rewrite is not automatically safer or more maintainable. Prefer targeted Rust use where there is an in-tree user, a supported abstraction, a clear safety benefit and subsystem maintainer agreement. Avoid dual implementations that fragment fixes and hardware coverage.

### Challenge 5 — runtime PM and asynchronous work

**Scenario:** A Rust worker owns a device reference and performs register I/O while runtime suspend starts.

The design needs a PM reference/usage contract, cancellation/drain, and a state transition that prevents new work after suspend begins. Lifetimes of the Rust object and the powered hardware are distinct: a valid object reference does not guarantee clocks or power are enabled.

## 11. Debugging and validation strategy

| Failure | Evidence to collect | Likely invariant to test |
|---|---|---|
| UAF after remove | KASAN, callback trace, refcount/lifecycle logs | No callback after final release |
| Deadlock | lockdep, lock ordering, work/IRQ trace | No wait while holding lock needed by callback |
| DMA corruption | IOMMU fault, descriptor dump, DMA API debug | Mapping/direction/ownership correct |
| Probe leak | fault injection at each acquisition | Reverse-order unwind |
| Suspend race | PM trace, worker state, clock status | Work cannot access powered-off device |
| ABI/layout mismatch | compiler/bindgen output, C static assertions | C/Rust layout and calling convention agree |

Recommended tools: KASAN, KCSAN, lockdep, UBSAN, kmemleak, DMA API debugging, fault injection, KUnit, kselftest, ftrace and dynamic debug. Add tests at the abstraction boundary as well as the leaf driver. A passing Rust compiler does not prove the abstraction sound.

## 12. Source walkthrough: exact v7.4-rc5 references

- [Rust Quick Start](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/rust/quick-start.rst)
- [Rust general information](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/rust/general-information.rst)
- [Rust coding guidelines](https://github.com/torvalds/linux/blob/v7.4-rc5/Documentation/rust/coding-guidelines.rst)
- [Rust sample modules](https://github.com/torvalds/linux/tree/v7.4-rc5/samples/rust)
- [Rust kernel abstractions](https://github.com/torvalds/linux/tree/v7.4-rc5/rust/kernel)
- [Generated bindings and helpers](https://github.com/torvalds/linux/tree/v7.4-rc5/rust)
- [Pin-init implementation](https://github.com/torvalds/linux/tree/v7.4-rc5/rust/kernel/init)
- [Rust Kconfig](https://github.com/torvalds/linux/blob/v7.4-rc5/lib/Kconfig)

Useful rendered references: [Rust documentation v7.4-rc5](https://www.kernel.org/doc/html/v7.4-rc5/rust/index.html), [kernel crate API v7.4-rc5](https://rust.docs.kernel.org/kernel/).

## 13. Exercises

**Beginner**
1. Explain ownership transfer for a driver state object from probe to remove.
2. Why is a borrow not automatically a cross-CPU synchronization primitive?
3. Explain why `Result` is preferable to silently ignoring a failed resource acquisition.

**Intermediate**
4. Design a pinned callback context and state the exact callback-unregister guarantee needed before free.
5. Draw the unsafe boundary for a wrapper around a C register access API.
6. Compare a Rust RAII resource wrapper with devres. Which lifetime assumptions differ?

**Advanced / staff**
7. Design a Rust DMA ring abstraction that cannot unmap buffers while descriptors remain device-owned. State which guarantees are type-level and which require hardware quiescence.
8. A C subsystem invokes a callback from hard IRQ context. Design a Rust-facing API that prevents sleeping operations in that callback.
9. Propose an incremental path to add Rust support to a subsystem without creating a duplicate driver or exposing raw bindings.
10. Define an upstream acceptance and validation plan for a new Rust abstraction used by two drivers.

## 14. Knowledge check — answer checkpoints

1. **Does Rust eliminate all kernel memory bugs?** No. Unsafe code, incorrect abstractions, FFI, hardware lifetime, logic errors and races remain.
2. **Why separate bindings and abstractions?** Bindings expose declarations; abstractions enforce safe ownership and usage contracts.
3. **Does Pin keep an object alive?** No. It constrains movement; ownership/refcounting controls lifetime.
4. **Does a Rust mutex automatically work in hard IRQ?** No. Context and lock semantics must match.
5. **Can Drop stop a DMA engine?** Not generically. A documented device stop/reset/quiescence protocol is required.
6. **Should leaf drivers use generated bindings directly?** Prefer subsystem abstractions; raw bindings are low-level unsafe boundary material.
7. **What if an abstraction is missing?** Design and upstream the abstraction with a real user rather than bypassing it in a leaf driver.
8. **Is a Rust rewrite automatically preferable?** No. Compare safety benefit, API coverage, maintainer capacity, duplication and lifecycle cost.

## 15. Key takeaways

- Rust adds compile-time ownership and aliasing constraints, not a substitute for kernel engineering.
- The quality of the safe abstraction layer determines much of the safety benefit.
- Pinning, references, locking and DMA quiescence solve different problems.
- FFI callbacks and asynchronous teardown are where careful lifetime design matters most.
- Build against the exact target kernel; APIs and supported toolchains evolve.
- Upstreamability includes maintainers, subsystem fit, tests and avoiding unnecessary duplicate drivers.

**Next:** Lesson 35 — Linux security architecture: capabilities, credentials, namespaces, LSM hooks, seccomp, BPF LSM and driver attack surfaces.
