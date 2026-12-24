# 01 – Double free of `job->cmd` with an invalid command stream

**File:** `drivers/gpu/drm/imagination/pvr_job.c`
**Fixes:** `eaf01ee5ba28` ("drm/imagination: Implement job submission and scheduling"), v6.8
**Origin:** `0001-drm-imagination-fix-double-free-of-job-cmd.patch` of testGpuFwLinuxPvr (formerly
linuxfwtest), test `submit-inval`

## The bug

`pvr_job_process_stream()` allocates `job->cmd` and calls `pvr_stream_process()`. If the stream is
rejected, it calls `kfree(job->cmd)` but **does not clear the pointer**. `create_job()` then drops
the job, and `pvr_job_release()` calls `kfree(job->cmd)` again.

## How to trigger it

Any `DRM_IOCTL_PVR_SUBMIT_JOBS` with an invalid stream: too short, too long, a non-zero padding word,
a wrong extension header. No privilege is needed, only opening `/dev/dri/renderD*`.

A few hundred of these submissions corrupt the slab: an oops in `ksoftirqd` ("Unable to handle kernel
paging request"), or the machine hangs.

## The fix

```c
	err = pvr_stream_process(pvr_dev, cmd_defs, stream, stream_size, job->cmd);
	if (err) {
		kfree(job->cmd);
		job->cmd = NULL;
	}
```

The `kfree(NULL)` in the release is harmless.
