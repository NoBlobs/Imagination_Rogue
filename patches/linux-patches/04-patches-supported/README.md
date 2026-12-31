# Optional GPU support promotions

Use one of these commands from the Linux patch directory with a local v7.4 checkout.
Each creates a separate test branch. The default series remains experimental.

```sh
./apply-patches.py --supported k1   --branch pvr-supported-k1
./apply-patches.py --supported k3   --branch pvr-supported-k3
./apply-patches.py --supported both --branch pvr-supported-both
```

| Selection | Applied after folder 03 | Expected tree after 04 |
|---|---|---|
| K1, BXE-2-32 MC1 (36.29.52.182) | 0001 | `1f52ee2e1decdbb68cf5f66ed3dc7e8dd34d7d65` |
| K3, BXM-4-64 MC1 (36.56.104.183) | k3-only.mbox | `08282c23d2c0d1c75fb882ab97612a4fe1ab4869` |
| Both | 0001 then 0002 | `ce013731fcc7e3978991de2a42b5287edee50b42` |

The two experimental BVNCs share one return statement. Patch 0002 removes that
statement after 0001 moves K1 into the supported group. The standalone rendering
of the K3 change keeps the K1 case and its experimental return. Never apply both
renderings of the K3 change together.

Test the selected GPU with the module parameter `exp_hw_support` omitted.
The other GPU must still require opt-in when testing a single promotion.
These are local candidates pending [hardware qualification](../plan.md#04-patches-supported--validation-per-gpu).
