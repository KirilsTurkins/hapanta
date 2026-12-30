# Retail reporting

[Runnable examples](../README.md) · [All workloads](../../../README.md#workloads) · [Hapanta](analytics.hap) · [C](analytics.c) · [C++](analytics.cpp) · [Rust](analytics.rs) · [Go](analytics.go) · [Java](Analytics.java)

Turn an unsorted month of fixed-width invoices into reconciled daily and monthly sales books. The service measures decimal parsing, classification, per-store accounting, monthly consolidation, leader selection and CSV production in a single call.

| Profile | Small | Standard | Business mix |
| --- | ---: | ---: | --- |
| `sales_report` | 8,192 records | 131,072 records | Uniform dates and stores. Each invoice initially has a 9% chance of being a return. |
| `refund_audit` | 8,192 records | 131,072 records | Half the records on average are forced to be returns and mapped to days 0–3 and stores 0–2. The remainder use the ordinary mix. |

In both profiles every 29th record, starting at index zero, becomes void after those choices. A negative daily net is possible.

## Input and accounting

Each 12-byte ASCII record has the form `DDSSKQQPPPP` followed by LF.

| Field | Width | Value |
| --- | ---: | --- |
| Day `DD` | 2 | 00–30 |
| Store `SS` | 2 | 00–15 |
| Action `K` | 1 | 0 sale, 1 return, 2 void |
| Quantity `QQ` | 2 | 01–09 |
| Price `PPPP` | 4 | 0001–9999 cents per unit |

The feed decoder produces invoices with an amount of `quantity × price`. For each of 31 days the ledger tracks two counts, gross sales, refund value and a signed net balance per store. A sale adds its amount to gross and to the store. A return increases the positive refund total and subtracts from the store. A void changes nothing.

The monthly close combines all daily books, including their 16 store balances. Before publishing each period, the service checks that the balances sum to `gross − refund`. The store with the highest net wins. Ties go to the lowest store ID. Empty days have leader 0. The monthly leader comes from the monthly net balances.

## Output and worked example

The CSV has a header, rows 0 through 30 for the days, and row 31 for the month. Values are decimal with no leading zeroes, amounts stay in cents and every line ends in LF.

```text
00020020150
00010030100
00032099999
01011010050
```

On day 0 stores 2 and 1 sell 300 cents each. Store 3's record is void. Store 1 wins the tie. On day 1 store 1 refunds 50 cents, leaving store 2 ahead for the month. The first three output lines are

```csv
day,sales,returns,gross,refund,leader
0,2,0,600,0,1
1,0,1,0,50,0
```

After 29 empty days the final row is `31,2,1,600,50,2`. The independent reference posts each invoice directly to both its day and the month. The worked test checks the complete CSV, including the empty rows.

## Run the example

From the repository root with `hapanta` on your `PATH`, run

```sh
hapanta run tools/benchmarker/suites/macro/analytics/analytics.hap
hapanta test tools/benchmarker/suites/macro/analytics/analytics.hap
```

In `SampleReport`, store 1 and store 2 initially tie. Compare the row for day 0 with the month total after store 1 accepts a return. Change the refund amount to zero and observe which store leads.
