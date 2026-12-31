# Fragment preemption

[Patch 01](01-ctx-switch/) enables fragment preemption on the tested K1 and K3 GPU variants. The driver selects the policy at firmware initialization. Use `powervr.ctx_switch=none` to disable preemption or see the [engine names](01-ctx-switch/#boot-time-override) to test another configuration.
