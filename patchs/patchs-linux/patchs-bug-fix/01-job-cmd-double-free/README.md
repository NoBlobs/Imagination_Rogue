# 01 – Double free de `job->cmd` num stream de comando inválido

**Arquivo:** `drivers/gpu/drm/imagination/pvr_job.c`
**Fixes:** `eaf01ee5ba28` ("drm/imagination: Implement job submission and scheduling"), v6.8
**Origem:** `verificar/linux-bugfixs/0001-drm-imagination-fix-double-free-of-job-cmd.patch`
(testGpuFwLinuxPvr, antigo linuxfwtest, teste `submit-inval`)

## O bug

`pvr_job_process_stream()` aloca `job->cmd` e chama `pvr_stream_process()`.
Se o stream for rejeitado, faz `kfree(job->cmd)` mas **não zera o ponteiro**.
O `create_job()` então solta o job, e `pvr_job_release()` faz
`kfree(job->cmd)` de novo.

## Como disparar

Qualquer `DRM_IOCTL_PVR_SUBMIT_JOBS` com um stream inválido: curto demais,
longo demais, palavra de padding diferente de zero, cabeçalho de extensão
errado. Não precisa de privilégio, basta abrir `/dev/dri/renderD*`.

Algumas centenas dessas submissões corrompem o slab: oops em `ksoftirqd`
("Unable to handle kernel paging request") ou a máquina trava.

## A correção

```c
	err = pvr_stream_process(pvr_dev, cmd_defs, stream, stream_size, job->cmd);
	if (err) {
		kfree(job->cmd);
		job->cmd = NULL;
	}
```

`kfree(NULL)` no release é inofensivo.
