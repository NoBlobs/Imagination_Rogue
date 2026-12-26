// SPDX-License-Identifier: GPL-2.0-only
/* Test only: set the rate of the GPU clock of the K1 while powervr is not loaded. */
#include <linux/clk.h>
#include <linux/clk-provider.h>
#include <linux/module.h>
#include <linux/of.h>

static ulong rate;
module_param(rate, ulong, 0400);
/* Enables left behind by a driver that is gone: give back at most this many. */
static uint drain;
module_param(drain, uint, 0400);

static int __init gpuclk_init(void)
{
	struct device_node *np = of_find_compatible_node(NULL, NULL, "spacemit,k1-gpu");
	struct clk *clk;
	ulong old;
	int err = 0;
	uint n = 0;

	if (!np)
		return -ENODEV;
	clk = of_clk_get_by_name(np, "core");
	of_node_put(np);
	if (IS_ERR(clk))
		return PTR_ERR(clk);
	old = clk_get_rate(clk);
	while (n < drain && __clk_is_enabled(clk)) {
		clk_disable_unprepare(clk);
		n++;
	}
	if (n)
		pr_info("gpuclk: gave back %u enables\n", n);
	if (rate != 307200000 && rate != 819200000 && rate != 1000000000)
		err = -EINVAL;
	else if (__clk_is_enabled(clk))
		err = -EBUSY;
	else if (clk_round_rate(clk, rate) != rate)
		err = -ERANGE;
	else
		err = clk_set_rate(clk, rate);
	pr_info("gpuclk: %lu -> %lu Hz, wanted %lu, err %d\n", old, clk_get_rate(clk), rate, err);
	clk_put(clk);
	return err;
}

static void __exit gpuclk_exit(void)
{
}

module_init(gpuclk_init);
module_exit(gpuclk_exit);
MODULE_DESCRIPTION("Test only: rate of the GPU clock of the SpacemiT K1");
MODULE_LICENSE("GPL");
