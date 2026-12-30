# Choose and verify a collection

[Library](../../README.md) · [Guides](../README.md) · [std.collections](../../modules.md#collections) · [Core packages](../../packages.md#core)

Start with a positional vector for a single sort, grouping, membership test or slice. Keep a collection when several operations must agree about ordering, multiplicity, capacity or eviction. All collection operations are pure. A caller supplies time and comparison policy explicitly.

The [catalog](../../catalog/arrays.md#collection-snapshots-and-sequence-algorithms) describes result tags and input forms. <!-- checkout -->

For disjoint sets, bidirectional maps, range queries, persistent vectors, text searches and stream summaries, see [Indexes and streaming summaries](indexes.md).

## Carry snapshots through a workflow

Keep the returned state even when a cache lookup misses. A miss can remove expired entries. Popping the original queue twice reads the same item. Use `popped.queue` or `popped.ring` to advance.

```hapanta
"Undo the last edit and keep the original history" ⊨
    start ← std.collections.deque.Empty ⟨⟩
    one ← start std.collections.deque.PushBack "insert"
    two ← one std.collections.deque.PushBack "indent"
    ⟨popped: undo⟩ ↞ std.collections.deque.PopBack two
    undo.value ≡ "indent"
    (std.collections.deque.PopBack undo.queue).popped.value ≡ "insert"
    (std.collections.deque.PopBack two).popped.value ≡ "indent"
```

The [warehouse workflow](../../../../library/tests/cases/core/warehouse.hap) uses exact product counts to reject a shortage and retry the original order after replenishment. The [editor workflow](../../../../library/tests/cases/core/editor.hap) uses a merge conflict to schedule a rescan. Its symbol filter only rules out absent candidates. A hit still requires an exact lookup. <!-- checkout -->

## Reason about cost and correctness

These invariants apply to constructor results and their descendants. Treat their internal fields as private. Use keys of a consistent form and a deterministic, pure comparison or resolution verb. Mutating a representation by hand, varying a comparator between calls, or changing the resolver's result form violates the preconditions.

Each empty constructor establishes the corresponding invariant. The following arguments describe the induction step. Costs count comparisons, logical slots and temporary results. Persistent snapshots can keep prior storage alive. A vector edit can copy the entire vector even when only one position changes.

| Operation | Why the invariant survives | Work and storage to budget |
| --- | --- | --- |
| Merge or compare maps | Each key has one index. Gathering right keys against the left gives conflicts in right order. Replacing values preserves indices. Appending only misses keeps keys unique. Reversing the probe direction for differences yields old-order changes and removals. | Bulk membership and index searches plus linear temporary vectors. Whole-key comparison and hashing depend on the key size. A resolver runs once per matching key in right order. |
| Count keys | Equality groups partition the input. Each group contributes one positive count. An adjustment rejects a negative result and removes zero, preserving the sum of accepted changes. | Grouping uses up to one position per input. The output has one entry per distinct key. Exact count storage grows with magnitude. |
| Keep multiple values | Each group gathers increasing input positions. Appending and deleting just the first matching position preserve the other occurrences. | One value slot per occurrence. A deletion can scan and copy the group as well as rebuild the key index. |
| Search ordered keys | The lower bound skips every smaller key. One reverse comparison distinguishes a tie from a gap. Replacing a tie or inserting at the gap preserves strict order between adjacent keys. Two lower bounds delimit a half-open range. | Initial grade and tie detection. Logarithmic point probes, two probes plus output for a range. Flat edits can copy all rows. |
| Pop a deque | Appending the reversed back half to the front gives the logical sequence. When one half is exhausted, moving and reversing the far portion preserves that sequence, including odd lengths. | Constant many vector operations. Rebalancing touches up to the number of items. No constant-time promise for immutable vector updates. |
| Pop a heap | Compare priority first and arrival number on a tie. The winning root precedes both remaining trees. Relinking places the lower-rank child on the right. A rank of `r` therefore requires at least `2^r − 1` nodes. | A right spine is logarithmic. Insertion follows one spine and removal melds two. Each visited pair needs at most one priority comparison. |
| Combine flags | Index `i` selects byte `floor(i/8)` and bit `i mod 8`. Checked writes and equal-length Boolean operations leave padding clear. Adding the two nibble weights gives the byte population. | Exactly `ceil(n/8)` payload bytes. Counting and set algebra visit the packed bytes. |
| Complete text | Each sorted edge names one scalar. An edit changes only one terminal and its ancestors. Pruning requires both an absent terminal and no children. Visiting a terminal before its children yields prefix-first scalar order. | One search per scalar. Completion visits the matching subtree until the output limit. The limit bounds words, not scalar lengths or intermediate traversal. Budget for path copies on deep input. |
| Retain a ring | Item `i` occupies `(head + i) mod capacity`. At capacity the next slot equals the head. Advancing it discards exactly the oldest item. Pop clears the released slot. | Fixed slot count. Enumeration reads one or two consecutive slices and returns one box per live item. |
| Expire and evict | Every surviving deadline exceeds the last supplied time. Positive TTL makes repeating that time safe. Touching a row moves it to the most recent end. The first minimum frequency therefore breaks LFU ties by recency. | At most capacity rows. Lookup, expiry, victim selection and copying can all be linear. |
| Test probable membership | An odd stride is coprime to a power of two, so probes cannot repeat within a key. Adding only sets flags. The same byte vector recomputes the same probes, which excludes false negatives in later snapshots. | Hash every input byte and use at most 64 probes. Allow for a packed-vector copy per changed flag. Saturation can make every query positive. |

Apply input bounds before allocating a ring or bitset, accepting untrusted text, or grouping an unbounded stream. A valid count may still exceed available memory. The Bloom filter has no adversarial collision guarantee. Never use a positive response alone to authorize an action or suppress a required write.

## Reproduce the checks

Save the deque example above as `history.hap` and run `hapanta test history.hap`. The last two assertions check different snapshots. The updated queue ends in `insert`, and the original still ends in `indent`. To test your own collection, keep a copy of the input and check both the returned state and the original after an edit.

Run `hapanta test library/tests/cases/core/collection_laws.hap` and repeat with `--no-opt`. The [application tests](../../../../compiler/tests/app/collection_algorithms_test.go) compare seeded traces with independent slice, sort and map models. The [timing fixture](../../../../library/tests/benchmarks/collections_cost.hap) measures one workload per changed module and separate read workloads for the deque, ring and Bloom filter. Run it with `hapanta run library/tests/benchmarks/collections_cost.hap --grant timer --grant stdout`. Each row gives the median of seven elapsed times in nanoseconds after a warm-up. Compare builds on the same host. These measurements impose no timing guarantee. <!-- checkout -->

Keep the application data needed to rebuild a snapshot when switching builds. The internal representation and Bloom hash layout have no persistence contract.

The [core collection package](../../../../library/packages/core/collections/package.hap) owns these operations. Review compatibility before changing key equivalence, tie order, expiry boundaries or failure tags. <!-- checkout -->

## Design references

The contract review compared [ordered map replacement](https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/util/LinkedHashMap.html), [range boundaries](https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/util/NavigableMap.html), [list-valued groups](https://guava.dev/releases/33.4.8-jre/api/docs/com/google/common/collect/ListMultimap.html), [counting and deque operations](https://docs.python.org/3/library/collections.html), [priority tie handling](https://docs.python.org/3/library/heapq.html#priority-queue-implementation-notes), [packed set operations](https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/util/BitSet.html), [prefix enumeration](https://algs4.cs.princeton.edu/code/javadoc/edu/princeton/cs/algs4/TrieSET.html), [bounded circular storage](https://www.boost.org/doc/libs/latest/doc/html/circular_buffer.html), [eviction policies](https://redis.io/docs/latest/develop/reference/eviction/) and [double hashing](https://www.eecs.harvard.edu/~michaelm/postscripts/rsa2008.pdf). The Hapanta contracts specify the exact policies, including positive counts, deterministic LFU ties and immutable snapshots.
