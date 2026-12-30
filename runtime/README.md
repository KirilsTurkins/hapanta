# Native runtime

[Runtime design](../docs/implementation/runtime.md) · [Standard library](../docs/library/README.md) · [Build and test](../docs/implementation/testing.md)

Start with [the build targets](Targets.cmake) to see which native libraries a generated application links. [Core](core/) owns values and lifetimes, [array](array/) implements array operations and [platform](platform/) isolates host services. The [standard library adapters](standard/) expose host operations and primitives to [Hapanta packages](../library/packages/). Keep format rules, lookup tables and policy in the package that owns the public interface. For example, the runtime supplies clock readings and [calendar](../library/packages/time/civil/calendar.hap) resolves named zones without a host clock or a system database.

Group adapters by application, data, desktop, network, security, storage, system or web. Keep each implementation basename unique. [Staging](../cmake/StageRuntime.cmake) preserves flat installed implementation paths for native source lookup and retains header subdirectories. Keep source markers intact.

After a change, rebuild the [verification configuration](../docs/implementation/testing.md#run-the-tests). Run the affected [runtime tests](tests/) and the [library cases](../library/tests/README.md). Check installed source lookup with `ctest --preset verify -R '^standard[.]sources$'` from the checkout root.
