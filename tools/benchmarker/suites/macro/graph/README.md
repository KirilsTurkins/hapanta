# Transit journey planner

[Runnable examples](../README.md) · [All workloads](../../../README.md#workloads) · [Hapanta](graph.hap) · [C](graph.c) · [C++](graph.cpp) · [Rust](graph.rs) · [Go](graph.go) · [Java](Graph.java)

Load a network, serve passenger requests, reuse cached itineraries and publish a journey manifest. The same service handles normal routes, repeated requests and temporary closures. Each call rebuilds the network, initializes a fresh cache and answers the entire request stream.

| Profile | Small | Standard | Routing policy |
| --- | ---: | ---: | --- |
| `transit` | 128 stations, 256 trips | 1,024 stations, 2,048 trips | All stations are open. |
| `closures` | 128 stations, 256 trips | 1,024 stations, 2,048 trips | Each request identifies one unavailable station. |

## Load the network and requests

All integers are unsigned 16-bit words in little-endian order. The first is the station count `n`. Exactly `4n` destination IDs follow in station order. The first two outgoing edges of station `i` lead to its next and previous neighbors on a ring. The final two destinations are independent uniform choices from `[0, n)`. Parallel edges and self-loops are valid.

The remaining `2n` requests are triples `(from, to, closed)`. Station IDs start at zero. The sentinel 65,535 means no closure. Every fourth request repeats the preceding triple. In the closure profile, a fresh request generally closes a random station. Even request indices close the forward ring neighbor. Indices congruent to 1 modulo 19 close the destination, overriding that rule.

## Serve a passenger

1. Map the triple to one of 64 cache slots using `(31 × from + 7 × to + closed) mod 64`. Reuse an encoded response only when the full key agrees. A collision replaces the old itinerary.
2. On a miss, reject a closed endpoint. An open station is reachable from itself in zero hops. Otherwise search by increasing hop count, exploring each station's edges in their stored order.
3. Record only the first predecessor of each discovered station. Backtrack to recover the earliest shortest route, including both endpoints. A search with an empty frontier and no destination yields an empty path.
4. Serialize the three request words, the path length in **stations**, and every path station. Append a separate response for every passenger, including cache hits.

The controller walks the reverse graph from the destination to compute distances. It then takes the first outgoing edge that decreases the remaining distance. This checks both the minimum length and the exact tie break.

## Worked example

The example has four stations. Its ordered adjacency rows are `[1,2,0,0]`, `[3,0,1,1]`, `[3,0,2,2]` and `[0,3,3,3]`. It submits eight requests.

| From | To | Closed | Response |
| ---: | ---: | --- | --- |
| 0 | 3 | None | 0 → 1 → 3 |
| 0 | 3 | None | 0 → 1 → 3 from cache |
| 0 | 3 | 1 | 0 → 2 → 3 |
| 0 | 3 | 2 | 0 → 1 → 3 |
| 0 | 3 | 0 | Unavailable |
| 0 | 3 | 3 | Unavailable |
| 2 | 2 | None | 2 |
| 3 | 2 | 0 | Unavailable |

The final request has open endpoints but no route. The worked fixture checks the full manifest, including zero-length responses for all three failures.

## Run the example

From the repository root with `hapanta` on your `PATH`, run

```sh
hapanta run tools/benchmarker/suites/macro/graph/graph.hap
hapanta test tools/benchmarker/suites/macro/graph/graph.hap
```

`SampleTrips` prints the itinerary for each request. The first repeat is a cache hit. Closing station 1 sends the next trip through station 2, and the final request prints `unavailable`.
