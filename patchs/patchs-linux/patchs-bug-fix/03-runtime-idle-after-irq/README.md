# 03 – The GPU does not enter runtime suspend after a KCCB command

**File:** `drivers/gpu/drm/imagination/pvr_device.c`
**Fixes:** `cc1aeedb98ad` ("drm/imagination: Implement firmware infrastructure and META FW support"),
v6.8. It is the commit that created `pvr_kccb_send_cmd()` and put `pvr_kccb_is_idle()` in the idle
test.
**Origin:** `0003-drm-imagination-recheck-runtime-idle-after-fw-irq.patch` of testGpuFwLinuxPvr
(formerly linuxfwtest), test `pm-idle`

## The bug

`pvr_kccb_send_cmd()` calls `pvr_power_get()`, writes the command to the KCCB and calls
`pvr_power_put()` right away. That put runs the `runtime_idle` callback (`pvr_power_device_idle()`)
almost always **before** the firmware reads the command. `pvr_kccb_is_idle()` sees
`write_offset != read_offset` and the callback returns `-EBUSY`.

The PM core does not retry a refused idle, and nothing else asks for one:

- the IRQ thread only calls `pm_runtime_mark_last_busy()`;
- the watchdog uses `pm_runtime_get_if_in_use()`, which does nothing when the count is 0.

Jobs are not affected, because they hold a PM reference until they finish. But when the last thing
the driver does is a KCCB command without a reference (the `CLEANUP` when a VM, context, free list or
HWRT dataset is destroyed or the fd is closed, or the `MMUCACHE` after `VM_UNMAP`), the GPU stays on
until some later operation drops a reference, which may never happen.

## Symptom

Creating a VM and closing the fd leaves the GPU active indefinitely
(`/sys/.../power/runtime_status` = `active`). It only suspends when the test process exits. There is
no crash, but the GPU keeps using power and heating up.

## The fix

At the end of the firmware IRQ handling:

```c
	if (ret == IRQ_HANDLED)
		pm_request_idle(drm_dev->dev);
```

The command completion that the IRQ reports is exactly what makes the device idle.
`pm_request_idle()` only queues work, does nothing while there is a reference, and goes through
`pvr_power_device_idle()` before the autosuspend.

**Result (testGpuFwLinuxPvr `pm-idle`):** the GPU suspends in every round (5 of 5), in 1.2 s instead
of 30 s.

## Alternative considered

Holding the PM reference in `pvr_kccb_send_cmd()` until the firmware consumes the command would also
work, but it would have to wait in a path that does not block today. The `pm_request_idle()` in the
IRQ is smaller and covers every caller.
