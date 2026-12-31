# PowerVR UAPI 1.2

Apply after the common fixes and scheduler controls.

1. [Context state](01-context-state/) reports lost work and checks device removal.
2. [CPU-cached memory](02-cached-memory/) adds the cached BO flag.
3. [VM_BIND](03-vm-bind/) prepares asynchronous operations and adds unplug-safe VM binding.

The boot fix now belongs to [folder 02](../02-patches-bugs-fix/08-wait-for-fw-boot/).
Clock correlation is in folder 06 and job timestamps in folder 07.
Use `--uapi 1.2` for FWIF 1.1 or `--until 06` for FWIF 1.2 without changing UAPI.

The DRM version identifies the compiled kernel interface. Loading older firmware
on a 1.3 kernel leaves timestamps disabled. Mesa requires UAPI 1.3, FWIF 1.2
and the timestamp capability. Rebuild older local 1.2 kernels that included
timestamps to use them with current Mesa. These extensions are local.

The patches carry the author's `Signed-off-by`.