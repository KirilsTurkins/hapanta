# Marketplace settlement

[Runnable examples](../README.md) · [All workloads](../../../README.md#workloads) · [Hapanta](marketplace.hap) · [C](marketplace.c) · [C++](marketplace.cpp) · [Rust](marketplace.rs) · [Go](marketplace.go) · [Java](Marketplace.java)

A single invocation takes a month of checkout requests, settles the money, closes the sales books and creates a recoverable backup. It exercises cooperation between the order book, checkout service, [transaction engine](../database/README.md), [sales ledger](../analytics/README.md) and [archive service](../compression/README.md). These are the same components that the standalone cases use.

| Profile | Small | Standard | Traffic |
| --- | ---: | ---: | --- |
| `checkout` | 512 requests | 4,096 requests | A new request has a 22% chance of asking for a refund when a purchase is available. |
| `chargebacks` | 512 requests | 4,096 requests | The refund probability rises to 45%. |

Every eighth message repeats the preceding packet exactly. For a fresh refund the generator picks a prior purchase that has yet to receive a refund request. It can pick a declined order. The generator never sees the payment result.

## Requests and order state

The first 64 bytes hold opening balances from 160 through 255. Each remaining packet is eight bytes. Account and request IDs start at zero. Amounts use integer cents.

| Offset | Field | Purchase | Refund |
| ---: | --- | --- | --- |
| 0 | Action | 0 | 1 |
| 1–2 | Order ID, little-endian | Index of the original request | Index of the purchase to reverse |
| 3 | Customer | 0–31 | 0 |
| 4 | Store | 0–15 | 0 |
| 5 | Courier | 0–7 | 0 |
| 6 | Quantity | 1–3 | 0 |
| 7 | Unit price | 2–4 | 0 |

The order book resolves every refund against the original purchase. The checkout service remembers its status across the entire stream. A duplicate purchase never takes payment twice. A refund requires a paid order. It may succeed only once.

| Receipt | Meaning | State change |
| ---: | --- | --- |
| 0 | A debit would overdraw an account | Roll back the transfers. Mark a failed purchase as declined. |
| 1 | Purchase paid | Mark paid and post a sale. |
| 2 | Refund paid | Mark refunded and post a return. |
| 3 | Repeated purchase or already refunded order | Leave all balances and sales unchanged. |
| 4 | Refund for an unpaid order | Leave all balances and sales unchanged. |

## Settlement and close

1. An order for `q` units at price `p` debits customer account `buyer` by `q × p`. The funds enter escrow account `56 + (store mod 8)`.
2. Escrow pays `q × (p − 1)` to account `32 + store` and `q` to delivery account `48 + courier`. All three transfers commit together. Refunds reverse their directions and their order.
3. Only receipts 1 and 2 produce invoices. Request `i` belongs to day `floor(31 × i / n)`. Gross and refund amounts use the full price including delivery. The sales ledger reconciles each day and the month.
4. The service appends the four ASCII bytes `MKT1`, two little-endian 16-bit integers for request count and CSV byte length, one receipt byte per command, the 128-byte balance snapshot and the sales CSV. It zero-pads this bundle to a multiple of 1,024 bytes.
5. The backup service creates an indexed `HPA2` archive, reopens it and restores every file in reverse order. The entire archive is the benchmark response. The clock includes all five stages.

The independent reference moves money directly between buyers, merchants and couriers. It derives invoices from successful requests and checks the full serialized archive. The worked test also decodes a backup and checks the receipt stream, every balance, every CSV row and the padding.

## Worked example

A customer begins with 13 cents. Other accounts start at 10. The eight requests below exercise all five receipt values.

| Index | Action | Receipt | Customer balance |
| ---: | --- | ---: | ---: |
| 0 | Buy 3 units at 4 from store 1 with courier 2 | 1 | 1 |
| 1 | Repeat order 0 | 3 | 1 |
| 2 | Buy 2 units at 2 from store 2 | 0 | 1 |
| 3 | Refund order 2 | 4 | 1 |
| 4 | Refund order 0 | 2 | 13 |
| 5 | Repeat the refund | 3 | 13 |
| 6 | Buy 2 units at 3 from store 3 with courier 1 | 1 | 7 |
| 7 | Repeat order 6 | 3 | 7 |

Store 3 finishes with 14 and courier 1 with 12. All escrow accounts return to 10. The monthly CSV row is `31,2,1,18,12,3`. It reports two sales, one return, 18 gross, 12 refunded and store 3 in the lead.

## Run the example

[Run the marketplace example and its test](../README.md#run-the-marketplace). Compare the receipt codes with the [request trace](#worked-example) above.

`SampleClose` supplies `PayLocally` to `CheckoutFor`. This till applies the three legs as a single balance change and rejects any negative result. That works here because escrow receives the funds before it pays them out. The local example prints the receipts, customer balance and invoice totals.

In the benchmark, [the worker](../../../drivers/worker.hap) calls `MarketplaceFor` once to supply `ApplyTransaction`, `BankSnapshot`, `SalesReport` and `VerifiedBackup` from sibling modules in the build directory. Each timed checkout uses the same order reader, state transitions, escrow rules and invoice generation as the local example. It also commits through the journal, closes 31 daily books and the month, serializes the accounts, and verifies the backup.
