# Replicate commands and monitor peer health

[Library](../../README.md) · [Guides](../README.md) · [std.net](../../modules.md#net) · [Network packages](../../packages.md#network)

These modules use explicit state transitions. `std.net.raft` decides which log entries to commit. `std.net.membership` detects missed probes and spreads observations. A suspicion can be wrong. It must never change a Raft quorum.

Both modules accept monotonic times in a consistent unit chosen by the caller. They produce outgoing messages without performing I/O. Use a transport that authenticates both peers. Match the authenticated identity to `from` and enforce cluster identity before handing a decoded message to `Receive`. The wire encodings identify a format, and carry no proof of identity.

## Start a Raft group

Configure the same ordered `voters` and optional `learners` on every node. Together these lists admit up to 255 distinct, positive 32-bit IDs. The voter list must include at least one ID. The server ID must appear in one list. Learners replicate the log and snapshots and can later become voters. Use a heartbeat interval smaller than the election timeout. Supply fresh, independent random `jitter` from zero up to but excluding `election`. The deterministic values below make the election reproducible.

```hapanta
"Elect a leader and replicate the first entry to a majority" ⊨
    Node id ←
        config ← ⟨id: id, voters: 1‿2‿3, now: 0, election: 30, heartbeat: 5, jitter: 0⟩
        (std.net.raft.Start config).step.state
    state Deliver packet ←
        ⟨bytes: data⟩ ↞ std.net.raft.Encode ⊃ packet
        ⟨rpc: rpc⟩ ↞ std.net.raft.Decode data
        (state std.net.raft.Receive rpc).step
    ⟨step: candidate⟩ ↞ (Node 1) std.net.raft.Tick ⟨now: 30, jitter: 2⟩
    vote ← (Node 2) Deliver candidate.send[0]
    vote.persist
    leader ← candidate.state Deliver vote.send[0]
    leader.state.role ≡ "leader"
    leader.state.commit = 0
    replica ← vote.state Deliver leader.send[0]
    majority ← leader.state Deliver replica.send[0]
    majority.state.commit = 1
    (⊃ majority.apply[0]).noop
```

[Raft](https://raft.github.io/raft.pdf) requires a majority to elect the leader. A leader appends an empty no-op in the new term. It advances the commit index through a current-term entry replicated to a majority. A leader missing quorum contact steps down on a quorum check. Heartbeats, election retries, append conflicts and snapshot transfer are driven by `Tick` and `Receive`.

### Process every step in order

1. **Persist.** When `step.persist` is true, replace the durable Raft record with `step.stable` atomically and wait for durable completion. Stop on failure. A vote or append acknowledgement must never reach another node before this point.
2. **Install.** If `step.install` is true, restore the application from `step.state.snapshot` at `step.state.base`. Keep the application state and its last applied index consistent across crashes.
3. **Apply.** Visit the boxed entries of `step.apply` in index order. Advance the applied index for a `noop` without dispatching a command. Deduplicate client requests in the application and include that state in snapshots.
4. **Send.** Dispatch the boxed messages of `step.send` to the configured peers. Keep `step.state` for the next event. Reordering or losing replies should not cause the application to execute a command twice.

`state std.net.raft.Propose bytes` returns `notLeader` with the known leader ID or zero when unknown. A successful proposal may still have an empty `apply` vector. Reply to a client only after applying its command. A leader role alone does not establish a linearizable read.

```hapanta
"Replay only the unapplied suffix after a restart" ⊨
    config ← ⟨id: 4, voters: [4], now: 0, jitter: 0⟩
    ⟨step: start⟩ ↞ std.net.raft.Start config
    ⟨step: leader⟩ ↞ start.state std.net.raft.Tick ⟨now: 1000, jitter: 0⟩
    ⟨step: write⟩ ↞ leader.state std.net.raft.Propose b"put:1"
    write.state.commit = 2
    ⟨step: replay⟩ ↞ std.net.raft.Start config ∪ ⟨stable: write.stable, applied: 1⟩
    1 = ≢ replay.apply
    (⊃ replay.apply[0]).data ≡ b"put:1"
    ⟨step: compact⟩ ↞ write.state std.net.raft.Compact ⟨index: 2, snapshot: b"state:1"⟩
    compact.persist
    0 = ≢ compact.state.log
```

Compact only through an applied, committed index. An entry holds up to 65536 command bytes. The retained log accepts at most 65536 entries and 16 MiB of command data. A snapshot holds at most 16 MiB and travels as one message. Choose `batch` from 1 to 256 entries. The default is 64. Use a framed reliable carrier for large messages. `Encode` and `Decode` use Hapanta's `HR1` format. Your application supplies the transport, durable storage and snapshots.

### Serve a read without another log entry

Issue `state std.net.raft.ReadIndex token` **after** receiving the read request. Choose a strictly increasing positive 32-bit token per leadership term. The leader requires a committed entry from its own term and a committed voter configuration. A pending read blocks another read and a voter change. Writes can proceed. Continue ticking and delivering replies. Only a fresh majority can complete the read. An older heartbeat, a failed replication attempt, or any number of learner replies cannot complete it.

A nonempty `step.read` appears once. Match its term and token to the waiting client and apply through at least `step.read.index` before answering. A one-voter group can complete immediately. Abandon outstanding reads on leadership loss or restart. Until a timed-out client's request clears, keep driving the protocol and discard its eventual response. A term with an exhausted token space can still replicate commands.

### Change voters without splitting the group

Start prospective replicas as learners. Allow them to replicate while serving writes. Pass the desired voter IDs to `Reconfigure` on the leader. A `catchUp` result identifies the promoted replicas still behind the leader's last entry. Send heartbeats, process replies and retry. A `busy` result identifies a read, an earlier configuration change, or pending confirmation of leadership. A change to the same set, duplicate IDs and unadmitted IDs are invalid.

```hapanta
"Confirm a read and hand leadership eligibility to a learner" ⊨
    Node id ←
        config ← ⟨id: id, voters: [1], learners: [2], now: 0, jitter: 0⟩
        (std.net.raft.Start config).step.state
    state Deliver box ← (state std.net.raft.Receive ⊃ box).step
    ⟨step: elected⟩ ↞ (Node 1) std.net.raft.Tick ⟨now: 1000, jitter: 0⟩
    ⟨step: read⟩ ↞ elected.state std.net.raft.ReadIndex 7
    read.read ≡ ⟨token: 7, index: 1, term: 1⟩
    ⟨catchUp: [2]⟩ ≡ read.state std.net.raft.Reconfigure [2]
    replica ← (Node 2) Deliver elected.send[0]
    caught ← read.state Deliver replica.send[0]
    ⟨step: joint⟩ ↞ caught.state std.net.raft.Reconfigure [2]
    both ← replica.state Deliver joint.send[0]
    final ← joint.state Deliver both.send[0]
    final.state.commit = 2
    new ← both.state Deliver final.send[0]
    retired ← final.state Deliver new.send[0]
    retired.state.commit = 3
    retired.state.role ≡ "follower"
    retired.state.config.voters ≡ [2]
```

The first configuration entry takes effect on append. While `state.config.old` is nonempty, elections, replication and quorum checks require **separate majorities** in the old and new sets. After the joint entry commits, the leader automatically appends the final configuration. Only the new set counts toward that entry. A removed leader replicates it and steps down on commit. Removed peers remain admitted learners. Both entries are no-ops for the application. Persist them, advance the applied index and keep the original startup roster on restart. A conflicting suffix can undo an uncommitted configuration. Snapshots retain the configuration at the snapshot index.

### Frame Raft messages

The authenticated transport supplies the length of one complete `HR1` message. Each field below uses network byte order. The prefix contains three ASCII magic bytes, a one-byte kind, and three unsigned 32-bit integers for sender, receiver and term. Kinds 0 and 1 carry a vote request (last index and term) and reply (one Boolean byte). Kinds 2 and 3 carry an append and its reply. The append body has previous index, previous term and commit as 32-bit values, a 16-bit count and the entries. A reply has a success byte followed by previous index and matched index. Kinds 7 and 8 insert a positive 32-bit read token immediately after the prefix of an append and reply.

Each entry carries a 32-bit term, a one-byte marker, a 32-bit byte length and the payload. Marker 0 carries a command, 1 an empty no-op and 2 a configuration. A configuration stores old and new counts as one byte each, followed by those two ID lists as 32-bit values. A zero old count ends the joint transition. Snapshot kinds 4 and 6 start with the snapshot index and term. Kind 6 then includes the configuration index and the same two count-prefixed ID sets. The remaining bytes hold the application snapshot. Kind 5 replies in the append-reply layout. Upgrade every peer before using the extended kinds.

## Detect failures and refute suspicion

The [SWIM](https://www.cs.cornell.edu/projects/Quicksilver/public_pdfs/SWIM.pdf) style detector tracks up to 64 admitted IDs. Probe one peer at a time. Supply up to eight distinct other peers as `helpers`. A direct timeout starts indirect probing when helpers exist. A failed probe enters `suspect` before `dead`. Set `suspicion` long enough for an announcement and refutation to propagate.

```hapanta
"Let an indirect probe succeed when the direct packet is lost" ⊨
    Member id ←
        cfg ← ⟨id: id, members: 1‿2‿3, incarnation: 0, now: 0, timeout: 10, suspicion: 100⟩
        (std.net.membership.Start cfg).state
    state Deliver packet ←
        ⟨bytes: data⟩ ↞ std.net.membership.Encode ⊃ packet
        ⟨message: msg⟩ ↞ std.net.membership.Decode data
        (state std.net.membership.Receive ⟨now: 11, message: msg⟩).step
    ⟨step: first⟩ ↞ (Member 1) std.net.membership.Probe ⟨target: 2, helpers: [3], now: 0⟩
    ⟨step: indirect⟩ ↞ first.state std.net.membership.Tick 10
    indirect.state.probe.phase ≡ "indirect"
    via ← (Member 3) Deliver indirect.send[0]
    ack ← (Member 2) Deliver via.send[0]
    forward ← via.state Deliver ack.send[0]
    done ← indirect.state Deliver forward.send[0]
    done.state.probe.phase ≡ "idle"
    done.state.members.status ≡ "alive"‿"alive"‿"alive"
```

`Start` and `Admit` return `state`. `Probe`, `Receive`, `Schedule`, `Tick` and `Leave` return a `step` containing `state` and `send`. A member can refute suspicion by advancing its incarnation. Record a higher durable incarnation before announcing it, including after a restart. Tombstones retain `dead` and `left` observations. A late acknowledgement cannot clear a newer outstanding probe. Use `Admit` after authenticating a new identity or a newer incarnation. Send the messages from `Leave` before closing the transport.

### Schedule rounds with a reproducible order

Use `Schedule` as the timer entry point when you want the library to choose peers. Supply `seed` in 1–2147483646, a probe `interval` and optionally a `helpers` count from 0 to 8 (default 3) on the first call. Use a different seed for each process. The interval must cover a direct timeout and, if helpers are enabled, an indirect timeout. The upper bound is 3600000 time units. Subsequent requests supply only `now`. Keep calling `Receive` on arriving packets.

```hapanta
"Probe different peers in one scheduled round" ⊨
    Node id ←
        roster ← ⟨id: id, members: 1‿2‿3, incarnation: 0, timeout: 10, now: 0⟩
        (std.net.membership.Start roster).state
    ⟨step: first⟩ ↞ (Node 1) std.net.membership.Schedule ⟨now: 5, seed: 2, interval: 30, helpers: 1⟩
    ping ← ⊃ first.send[0]
    ⟨step: reply⟩ ↞ (Node ping.to) std.net.membership.Receive ⟨message: ping, now: 6⟩
    ⟨step: ack⟩ ↞ first.state std.net.membership.Receive ⟨message: ⊃ reply.send[0], now: 7⟩
    ⟨step: second⟩ ↞ ack.state std.net.membership.Schedule ⟨now: 35⟩
    (⊃ second.send[0]).to ≠ ping.to
```

`Schedule` advances failure timers before starting at most one new probe. It shuffles the eligible IDs once per round using `std.math.random`, skips departed peers and draws distinct healthy helpers. Newly admitted peers join on the next shuffle. A delayed call never tries to catch up with a burst of probes. Preserve the deterministic stream in the returned state. Exhausting it produces `exhausted`. Applications with their own selection policy can drive `Tick` and `Probe` separately.

A peer hearing gossip that it has failed advances its own incarnation and sends a refutation back to the sender. Persist that new value before sending. A newer admission cancels a stale probe of the replaced process.

`HM1` includes the bounded roster with each message. It is specific to this library. A peer can report observations only within the configured membership. Validate message origin, bound incoming work, and schedule periodic probes even if no packets arrive.

[Coordination fixture](../../../../library/tests/fixtures/network/coordination.hap) · [UDP peer](../../../../compiler/tests/app/network_coordination_test.go) · [Election and snapshot tests](../../../../library/tests/cases/network/raft.hap) <!-- checkout -->
