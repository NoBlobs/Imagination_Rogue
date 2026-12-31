# 08 – Wait for the firmware on each boot

**File:** `pvr_fw_startstop.c`

## The problem

The firmware sets `firmware_started` when it has booted, and `pvr_wait_for_fw_boot()` waits for it. The
driver only cleared it when the structure was created. After a runtime suspend the GPU loses its power
and the firmware boots again, but the driver found the value of the previous boot and did not wait.

Two effects: a firmware that does not boot again was not noticed there, and the time correlation code wrote the time
before the firmware started its own time base, which then replaced it.

## The change

`pvr_fw_start()` clears the field before it starts the firmware. The resume now takes as long as the
boot of the firmware. No job could run before that anyway.

## Verification

K1 (BXE-2-32) and K3 (BXM-4-64): `testGpuFwVulkan all` gives the same result as before with 0 resets, and
job timestamps go on after each power-off. A firmware that fails to boot after a resume was
not tested.
