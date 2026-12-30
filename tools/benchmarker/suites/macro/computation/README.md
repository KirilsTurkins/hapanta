# Warehouse fulfillment

[Runnable examples](../README.md) · [All workloads](../../../README.md#workloads) · [Hapanta](computation.hap) · [C](computation.c) · [C++](computation.cpp) · [Rust](computation.rs) · [Go](computation.go) · [Java](Computation.java)

Replay a stream of deliveries, purchase requests and cancellations across 16 products. Each product owns stock, a FIFO of outstanding purchases and delivery statistics. The service carries orders across events, can ship only part of an order and produces a replenishment report for every product.

| Profile | Small | Standard | Restock | Purchase | Cancel |
| --- | ---: | ---: | ---: | ---: | ---: |
| `fulfillment` | 4,096 events | 32,768 events | 47% | 43% | 10% |
| `backorders` | 4,096 events | 32,768 events | 21% | 69% | 10% |

The percentages describe the generating distribution. Normal traffic selects products uniformly. The backlog profile reduces the product ID modulo 4 for two out of every three events. This builds long queues for a few products while the remaining products continue to receive work.

## Event processing

Three unsigned bytes encode an event. They give the operation, product ID from 0 through 15, and quantity from 1 through 16. The zero-based position in the **entire** feed is the time of the event. Each product begins with 12 units on hand and an empty queue.

1. Operation 0 adds stock. Operation 1 appends a purchase with its event time and original quantity. Operation 2 cancels up to the requested number of pending units, starting with the oldest purchase.
2. While there is both stock and demand, use the smaller of the available stock and the remaining units of the oldest purchase. Record a shipment, decrease both quantities and remove the purchase only when its remaining quantity reaches zero.
3. Each purchase served by an event counts as one delivery. Shipping an order in two events counts twice. Cancelling units creates no shipment. A delivery of `u` units at event `t` adds `u × (t − placed)` to the cumulative wait.

The service may process events per product as long as it preserves their order and original timestamps. Hapanta groups indices and advances a cursor through each purchase book. The other workers dispatch events to product queues. The reference keeps a timestamp for every outstanding **unit**, an independent way to check partial shipments.

## Replenishment and worked example

The CSV contains the following header and 16 product rows, each terminated by LF.

```csv
sku,onhand,pending,shipped,cancelled,reorder,open,deliveries,wait
```

`pending` counts units. `open` counts distinct purchases still waiting. The replenishment quantity is `max(0, 20 + pending − onhand)`. Wait uses event positions, with no conversion to wall time.

| Time | Event for product 3 | Remaining FIFO after dispatch | Cumulative wait |
| ---: | --- | --- | ---: |
| 0 | Buy 16 | 4 | 0 |
| 1 | Buy 5 | 4, 5 | 0 |
| 2 | Cancel 2 | 2, 5 | 0 |
| 3 | Receive 4 | 3 | 10 |
| 4 | Buy 6 | 3, 6 | 10 |
| 5 | Receive 1 | 2, 6 | 14 |

At time 3 two units waited three events and two waited two events. At time 5 one unit waited four events. The resulting row is `3,0,8,17,2,28,2,4,14`. The worked test also requests a cancellation on product 7 with no open purchases and checks that no units disappear.

## Run the example

From the repository root with `hapanta` on your `PATH`, run

```sh
hapanta run tools/benchmarker/suites/macro/computation/computation.hap
hapanta test tools/benchmarker/suites/macro/computation/computation.hap
```

In `SampleReport`, trace SKU 3 from the first shortage through the cancellation and restock. Compare its final row with SKU 7, which receives a cancellation with no pending purchases.
