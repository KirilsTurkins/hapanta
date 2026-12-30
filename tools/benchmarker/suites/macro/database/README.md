# Ledger recovery

[Runnable examples](../README.md) · [All workloads](../../../README.md#workloads) · [Hapanta](database.hap) · [C](database.c) · [C++](database.cpp) · [Rust](database.rs) · [Go](database.go) · [Java](Database.java)

Replay a binary transaction journal into a 64-account store. The service stages transfers, rolls back a whole batch on failure, takes checkpoints and recovers the account store before continuing. The response carries both the audit decisions and the final balance snapshot.

| Profile | Small | Standard | Journal |
| --- | ---: | ---: | --- |
| `ledger` | 2,048 transactions | 16,384 transactions | Sources and destinations span 64 accounts. Transfer amounts range from 1 through 40. |
| `ledger_hot` | 2,048 transactions | 16,384 transactions | Source IDs are reduced modulo 6 and amounts increase by 0 through 79. Destinations still span all accounts. |

The hot profile concentrates debits on a few accounts, increasing the likelihood of an overdraft. The workload is single-threaded. It measures transaction and recovery work without lock contention.

## Journal and components

The first 64 unsigned bytes are the opening balances, each between 64 and 191. The rest of the journal consists of ten-byte records.

| Bytes | Interpretation |
| --- | --- |
| 0 | Commit flag, 0 to abort and 1 to request a commit |
| 1–3 | First transfer, with one byte each for source, destination and amount |
| 4–6 | Second transfer |
| 7–9 | Third transfer |

Every thirteenth transaction starting at index zero requests an abort. A generated self-transfer moves to the next destination modulo 64.

1. The journal reader decodes a transaction and its three transfer records.
2. The transaction stages a copy of the account store. Each debit checks the current staged balance, so the first transfer can fund the next. Any overdraft permanently fails the batch.
3. On success with the commit flag set, the staged store becomes current. The service appends 1 for a commit or 0 for a rollback.
4. After each group of 256 decisions, the checkpoint encoder writes the balances as 64 little-endian 16-bit integers. The decoder reconstructs the live store from those bytes. Later transactions see the recovered state.
5. The final response consists of `n` decision bytes followed by a fresh 128-byte snapshot. All stages count toward the time.

The reference replays into a private array per batch and retains the logical state across checkpoint boundaries. Equality covers every decision and every final balance. The [marketplace](../marketplace/README.md) also uses the transaction engine for escrow settlements.

## Worked example

Start the first three accounts at `[250, 240, 10]`. Other accounts each have 10 units.

- Transfer 30 from 0 to 1, 2 from 1 to 2, then 1 from 2 to 0. A commit leaves `[221, 268, 11]`.
- Move 1 from 1 to 2, then try to move 13 from 2 to 0. The balance is only 12. A final credit of 1 cannot repair the failed transaction. Roll back to `[221, 268, 11]`.
- Submit the first transaction again with the commit flag clear. The store remains unchanged.

The fixture then commits 253 balanced cycles, crosses the recovery boundary and posts one more transaction. The first three balances end at `[200, 292, 8]`. Their bytes begin `c8 00 24 01 08 00`, which checks that recovery preserved the high byte.

## Run the example

From the repository root with `hapanta` on your `PATH`, run

```sh
hapanta run tools/benchmarker/suites/macro/database/database.hap
hapanta test tools/benchmarker/suites/macro/database/database.hap
```

`SampleRecovery` starts with 250, 240 and 10 cents in the first three accounts. The last transaction uses the recovered high byte of account 1. The final balances are `[200 292 8]`.
