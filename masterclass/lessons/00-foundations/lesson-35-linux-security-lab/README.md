# Lesson 35 lab — layered Linux security policy model

This is a small C11 userspace teaching model. It is **not** a reimplementation of Linux credentials, capabilities, namespaces, LSM or seccomp, and it does not test kernel enforcement.

## Build and run

```sh
cc -std=c11 -Wall -Wextra -Werror -pedantic -O2 policy_model.c -o policy_model
./policy_model
```

Expected: four decisions, including one allowed request and denials at the capability, LSM and syscall-filter layers.

## What it models

- capability authority scoped to a modeled user-namespace identifier;
- object ownership/namespace relation;
- an LSM-style allow/deny callback;
- a seccomp-style syscall allowlist;
- the principle that all required layers must permit the request.

Try changing the request's namespace, capability bit, LSM result and syscall number. Rebuild after each change. For actual kernel behavior, use the kernel's namespace/seccomp selftests, LSM audit facilities and driver-specific tests.
