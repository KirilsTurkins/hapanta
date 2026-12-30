# Library contracts by domain

[Library](../README.md) · [Package index](../packages.md) · [Contribution guide](../maintainers/layout.md)

Use the [module index](../modules.md) to find a declaration by name. Use the tables here to find its owner, dependencies, direct access and stability. The catalog groups related definitions into *slices*. A slice can contain one or more public names. Every installed name appears in one row.

## Run an example

Domain pages link to practical guides or include tests directly. Copy a self-contained `hapanta` block to a UTF-8 file called `example.hap` and run `hapanta test example.hap`. In tables a record like `⟨rows,key⟩` lists field names. In a program supply values, such as `⟨rows: sales, key: _.customer⟩`. Examples marked `fragment` rely on their surrounding application.

Public names, access roles and stages are checked against the installed compiler. Examples demonstrate specific behaviors. A design requirement or a promotion criterion is a target for qualification. See the [declarations](../modules.md) and linked tests for the supported inputs in this checkout.

## Domains

| Area | Modules | Members |
| --- | --- | --- |
| [Numbers, text and boundaries](values.md) | 28 | 160 |
| [Arrays and analysis](arrays.md) | 90 | 442 |
| [Formats and command lines](formats.md) | 78 | 279 |
| [Execution and I/O](execution.md) | 44 | 213 |
| [Storage, HTTP and security](services.md) | 40 | 205 |
| [Email, messaging and RPC](messaging.md) | 39 | 246 |
| [HTTP, WebSocket and WebDAV](web.md) | 28 | 143 |
| [Encodings, identifiers, properties, compression and media](encodings.md) | 87 | 322 |
| [Internet protocols](protocols.md) | 70 | 452 |
| [Applications, persistence and work](application.md) | 15 | 60 |
| [Backend framework](backend.md) | 9 | 54 |
| [UI and site frameworks](interfaces.md) | 6 | 112 |
| [Testing and operations](practice.md) | 25 | 97 |

## Stages

| Stage | Status | Additional names | Cumulative public modules |
| --- | --- | ---: | ---: |
| F | Numeric conversion and text units used by other packages | 6 | 2 |
| A | Value foundations | 31 | 7 |
| B | Composition and scoped work | 1447 | 347 |
| C | Application primitives and ports | 268 | 394 |
| D | Required application frameworks, drivers and tools | 1033 | 559 |
| + | Incubation, including extensions to earlier modules | 0 | 559 |

## Reading a row

<!-- stdlib:counts -->

The standard library has **2785 names in 559 modules** owned by 254 source packages.

<!-- /stdlib:counts -->

Run `hapanta standard` to see every installed name, its stage and the location of its definition. Counts include values and forms as well as verbs. Stage `+` is reserved for APIs under evaluation.

A contract can depend on other contracts in the same or an earlier stage. Stages guide library maintenance. A program can use any public name in its installed edition.

In `data.table.lookup | data/tables | B | collections.map.index | pure | Join` the part before the final dot supplies the public module path without `std.`. The part after the dot names the slice. The only public spelling here is `std.data.table.Join`. Its owner is `hapanta/data/tables`. The dependency is the index contract in `std.collections.map`. A dash means no other library slice. The direct role is pure. A slice is a private grouping for design review. It can split without breaking callers. The [access vocabulary](../maintainers/contracts.md#access-vocabulary) defines every role.

Follow a row's dependencies before estimating the access needed by a complete program. Constructing a route can be pure even when the handler it stores later performs requests. The [catalog checker](../maintainers/checks.md) follows the declared edges. [Source inspection](../sources.md#inspect-or-change-the-source) shows the definitions selected in a particular build.
