# 03 – GPU não entra em runtime suspend depois de um comando KCCB

**Arquivo:** `drivers/gpu/drm/imagination/pvr_device.c`
**Fixes:** `cc1aeedb98ad` ("drm/imagination: Implement firmware infrastructure and META FW support"), v6.8.
É o commit que criou `pvr_kccb_send_cmd()` e pôs `pvr_kccb_is_idle()` no
teste de idle.
**Origem:** `verificar/linux-bugfixs/0003-drm-imagination-recheck-runtime-idle-after-fw-irq.patch`
(testGpuFwLinuxPvr, antigo linuxfwtest, teste `pm-idle`)

## O bug

`pvr_kccb_send_cmd()` faz `pvr_power_get()`, escreve o comando no KCCB e
logo faz `pvr_power_put()`. Esse put roda o callback `runtime_idle`
(`pvr_power_device_idle()`) quase sempre **antes** de o firmware ler o
comando. `pvr_kccb_is_idle()` vê `write_offset != read_offset` e o callback
devolve `-EBUSY`.

O PM core não tenta de novo um idle recusado, e nada mais pede:

- a thread de IRQ só chama `pm_runtime_mark_last_busy()`;
- o watchdog usa `pm_runtime_get_if_in_use()`, que não faz nada com contagem 0.

Jobs não sofrem com isso, porque seguram uma referência de PM até terminar.
Mas quando a última coisa que o driver faz é um comando KCCB sem referência
(o `CLEANUP` ao destruir VM, contexto, free list ou HWRT dataset ou ao
fechar o fd, ou o `MMUCACHE` depois de `VM_UNMAP`), a GPU fica ligada até
alguma operação futura soltar uma referência, o que pode nunca acontecer.

## Sintoma

Criar uma VM e fechar o fd deixa a GPU ativa indefinidamente
(`/sys/.../power/runtime_status` = `active`). Só suspende quando o
processo de teste sai. Sem crash, mas a GPU fica gastando energia e
esquentando.

## A correção

No fim do tratamento de IRQ do firmware:

```c
	if (ret == IRQ_HANDLED)
		pm_request_idle(drm_dev->dev);
```

A conclusão de comando que o IRQ reporta é justamente o que torna o
dispositivo ocioso. `pm_request_idle()` só enfileira trabalho, não faz nada
enquanto houver referência, e passa por `pvr_power_device_idle()` antes do
autosuspend.

**Resultado (testGpuFwLinuxPvr `pm-idle`):** a GPU suspende em todas as rodadas
(5 de 5), em 1,2 s em vez de 30 s.

## Alternativa considerada

Segurar a referência de PM em `pvr_kccb_send_cmd()` até o firmware consumir
o comando também resolveria, mas exigiria esperar dentro de um caminho que
hoje não bloqueia. O `pm_request_idle()` no IRQ é menor e cobre todos os
chamadores.
