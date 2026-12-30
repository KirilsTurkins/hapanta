# Maintaining the library

[Library](../README.md) · [Documentation](../../README.md)

Start with [the layout and contribution guide](layout.md) to choose an owner, trace dependents and update the generated indexes. For a new or revised guide, use the [Markdown layout](layout.md#library-markdown-layout).

A change to a public declaration can affect the package that owns it, the data it needs, the access a caller must provide and the installed applications that select it. Use the [catalog](../catalog/README.md) to trace those relationships. For the actual installed names use the [module index](../modules.md). See [edition compatibility](evolution.md#compatibility-regressions) for the behaviors older callers rely on.

## A change in one module

Consider a change to `std.http`. A response constructor can encode a body without needing a socket. A sender in the same module needs a client. Keep these differences visible in both the catalog and the resulting executable.

| What the author writes | What that selects | Required external authority |
| --- | --- | --- |
| `200 std.http.Json answer` | Response construction and encoding | None |
| `"/plans/day" std.http.Put {store Respond ⍵}` | A route description holding a handler | None to construct it |
| `⎕ client std.http.Send message` | One bounded request to an admitted origin | Client capability |
| `⎕ server std.http.Serve routes` | Route validation and an explicit serving scope | Listener capability and whatever each handler has been given |

The [HTTP module](../../../library/packages/web/http/core/http.hap) presents all four calls together. Compile a value-only program and it can run without a network grant. The [dependency test](../../../library/tests/hosts/dependencies.hap) examines the Windows imports of several real executables.

## Review a change

| To decide... | Read |
| --- | --- |
| Which application path fits a project | [Starters](../../guides/starters/README.md) and [what ships with each](distribution.md#project-matrix) |
| How one application crosses all layers | [A backend update from controller to storage](../../guides/starters/README.md#follow-an-update) |
| Where a public name, package, native body or provider belongs | [Architecture](architecture.md) and [package map](../packages.md#package-index) |
| What every operation must promise | [Contract card, failure taxonomy and lifetimes](contracts.md) |
| How two independent providers share a public port | [Two runnable port experiments](../../guides/providers.md) |
| How to support more domains | [Ecosystem and admission criteria](ecosystem.md) |
| Which shortcuts a native backend may take | [Performance obligations](performance.md) |
| How the boundaries hold under change | [Dispatch, reporting, file and embedding exercises](trials.md) |
| Which work should come first | [Compatibility, stages and qualification](evolution.md) |
| What a proposed dependency would bring along | [Run the design checks](checks.md) |

**Check this checkout.** [The source tests](../../../compiler/tests/app/sources_test.go) verify the installed declarations, link all the public names and prove a source edit changes execution. [The starter tests](../../../library/tests/hosts/projects.hap) exercise live applications. [The design checks](checks.md) compare the catalog, compiler registry, installed modules and dependency graph. Release qualification also requires the evidence listed in [Evolution](evolution.md#qualification).
