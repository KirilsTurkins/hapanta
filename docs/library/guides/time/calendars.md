# Dates, calendars and network time

[Library](../../README.md) · [Guides](../README.md) · [std.time](../../modules.md#time) · [Time packages](../../packages.md#time)

The parsers work on supplied values without reading the local clock or opening a connection. Unless indicated otherwise, invalid wire data returns `⟨invalid: ⟨⟩⟩`. Use the result tag before extracting a field.

[Contact and calendar exchange](../formats/contacts.md) · [Network protocols](../network/protocols.md)

## Internet timestamps

[std.time](../../../../library/packages/time/clock/time.hap) retains its strict wire profile. [std.time.timestamp](../../../../library/packages/time/internet/timestamp.hap) supports the broader [RFC 3339](https://www.rfc-editor.org/rfc/rfc3339.html) grammar and [RFC 9557](https://www.rfc-editor.org/rfc/rfc9557.html) annotations.

```hapanta
"Keep the local offset when serializing a timestamp" ⊨
    s ← "2022-07-08T02:14:07.0100+02:00[!Europe/Paris][u-ca=gregory]"
    ⟨parsed: x⟩ ↞ std.time.timestamp.ParseExtended s
    ⟨instant: t⟩ ↞ std.time.timestamp.Instant x.timestamp
    (std.time.FormatInstant t) ≡ ⟨formatted: "2022-07-08T00:14:07.01Z"⟩
    (std.time.timestamp.FormatExtended x) ≡ ⟨formatted: s⟩
```

* `Parse` returns `parsed` with `⟨date,hour,minute,second,fraction,offset⟩`. The fraction contains the digits after the decimal point. The offset distinguishes `Z`, `-00:00` and `+00:00`. `Format` uses uppercase T and Z. Year 0000 is valid in this representation.
* `Instant` returns `instant`, `precision`, `leapSecond` or `range`. It accepts extra zero precision. Unix time has no representation for a positive leap second. The explicit UTC leap-second list ends with December 2016 and needs updating if another leap is announced.
* `ParseExtended` returns `parsed` with `⟨timestamp,tags⟩`. Tags are ordered records with `key`, `value` and `critical`. The first tag may have an empty key for a zone. Unrecognized elective hints are retained. For duplicate elective keys use the first. Critical named zones are checked against the library’s offline transition index. Z and negative zero carry no preferred local offset. The supported critical calendar values are `gregory` and `iso8601`. Unknown critical and experimental keys fail.

[std.time.maildate](../../../../library/packages/time/internet/maildate.hap) reads and writes [RFC 5322](https://www.rfc-editor.org/rfc/rfc5322.html#section-3.3) date-time values. Omit the field name and trailing CRLF. `Parse` returns `parsed` with `⟨date,hour,minute,second,zone⟩`. `Format` writes an English weekday, seconds and numeric zone, preserving unknown `-0000`. The supported years are 1900–9999. Folding, comments, common obsolete zones and two- or three-digit years are accepted. [RFC 6854](https://www.rfc-editor.org/rfc/rfc6854.html) changes originator fields and leaves date-time syntax unchanged.

## Time zone files

For reproducible conversions, pass `⟨name: "Europe/Berlin", version: version⟩` to `std.calendar.InZone` or `std.calendar.Resolve`. Use the `version` returned by a successful named lookup. If the installed data has changed, `versionMismatch` gives the new release. Preserve the original transitions as a frozen table when results must remain independent of updates.

[std.time.tzif](../../../../library/packages/time/zones/tzif.hap) implements the binary layout of [RFC 9636](https://www.rfc-editor.org/rfc/rfc9636.html). `Decode` takes bytes and returns `zone` with `version` (1–4), `legacy`, `table` and `footer`. The primary table contains signed transition seconds in `at`, zero-based type indices in `index`, `types` records with offset seconds, DST bit and designation index, raw `names` bytes, leap records and both indicator vectors. Version 1 has identical legacy and primary tables. `Encode` returns `bytes` with canonical reserved header bytes.

`⟨name: "Example/City", version: "2026a"⟩ std.time.tzif.Rules zone` returns `rules` suitable for `std.calendar.InZone` and `std.calendar.Resolve`. The default uses type zero before the first transition and freezes the final offset after the last transition. Add `throughYear: 2050` to the identity record to expand a POSIX footer through 2050. This supports fixed offsets, Julian days, zero-based days and month/week/weekday rules. An empty footer returns `noFooter` when expansion is requested. Use the resulting table only in its covered interval. Tables with leap corrections, unspecified designations or offsets outside the calendar's range produce distinct refusals.

## Cron schedules

`std.app.schedule.Cron` reads five [cron fields](https://man7.org/linux/man-pages/man5/crontab.5.html) in minute, hour, day, month and weekday order. A schedule uses civil minutes. Resolve each candidate with a time zone and make an explicit choice for a gap or repeated hour.

```hapanta
"Next weekday across a weekend" ⊨
    ⟨schedule: rule⟩ ↞ std.app.schedule.Cron "30 8 * FEB-MAR Mon-Fri"
    friday ← ⟨date: ⟨year: 2024, month: 3, day: 1⟩, hour: 8, minute: 30⟩
    ⟨next: due⟩ ↞ rule std.app.schedule.Next ⟨after: friday, days: 4⟩
    due.date.day = 4
    (due.hour = 8) ∧ due.minute = 30
```

## Calendar interchange

[std.calendar.icalendar](../../../../library/packages/formats/organizer/calendar/icalendar.hap) implements a content-line profile of [RFC 5545](https://www.rfc-editor.org/rfc/rfc5545.html). `Parse` takes one CRLF-terminated VCALENDAR with VERSION and PRODID. The `calendar` is an ordered vector of boxed lines, including BEGIN and END. For `line ← ⊃ calendar[i]`, inspect `line.name`, `line.value` and `⊃ line.parameters`. Each boxed parameter has a lowercase name and a boxed vector of decoded text values. Property values retain their lexical form. `Format` checks the resulting object and folds UTF-8 lines to 75 octets.

| Operation | Supported behavior |
| --- | --- |
| `Escape`, `Unescape` | Encode and decode TEXT. Apply them only to fields whose value type is TEXT. |
| `EncodeParameter`, `DecodeParameter` | [RFC 6868](https://www.rfc-editor.org/rfc/rfc6868.html) caret, newline and quote escaping. Parsing and formatting apply these automatically. |
| `ParseDateTime` | Basic DATE or DATE-TIME with a UTC flag. A TZID parameter stays on its property. |
| `Recurrence` | Preserve rule parts and expose frequency, calendar scale, leap-month syntax and skip policy under [RFC 7529](https://www.rfc-editor.org/rfc/rfc7529.html). No recurrence expansion or conversion between calendar systems. |
| `Schedule` | Extract the [RFC 5546](https://www.rfc-editor.org/rfc/rfc5546.html) method, target kind, UIDs, organizers and attendees. Transport, reply processing and sequence reconciliation are up to the application. |
| `Availability` | Select complete [RFC 7953](https://www.rfc-editor.org/rfc/rfc7953.html) VAVAILABILITY blocks with their AVAILABLE windows. The caller applies precedence and computes free/busy periods. |

The parser preserves additional properties and checks selected constraints for [calendar metadata](https://www.rfc-editor.org/rfc/rfc7986.html), [participants, locations and resources](https://www.rfc-editor.org/rfc/rfc9073.html), [alarm acknowledgements and proximity](https://www.rfc-editor.org/rfc/rfc9074.html), [links and relationships](https://www.rfc-editor.org/rfc/rfc9253.html) and [task modes and status components](https://www.rfc-editor.org/rfc/rfc10051.html). Successful parsing alone does not establish every component's semantic validity. No alarm is fired, URI fetched or task executed.

[std.calendar.jscalendar](../../../../library/packages/formats/organizer/scheduling/jscalendar.hap) accepts [RFC 8984](https://www.rfc-editor.org/rfc/rfc8984.html) Event, Task and Group objects. `Parse` takes UTF-8 and returns `calendar` with a JSON cursor. It checks identity, update and start times, task due dates and group membership. Use `std.formats.json.At` and `std.formats.json.Patch` on the cursor, then `Write` for validated UTF-8 bytes. Optional properties outside these checks pass through.

## Network time

[std.net.ntp](../../../../library/packages/network/time/ntp.hap) implements [NTPv4](https://www.rfc-editor.org/rfc/rfc5905.html) packet and client operations. It does not discipline the system clock.

* `Timestamp t` returns an unsigned 32.32 wire integer. `pivot Instant stamp` selects the era nearest the supplied instant. Keep the pivot within 68 years.
* `Request sent` returns bytes. `Decode` returns a packet. `Encode` returns bytes. Root delay and dispersion are raw 16.16 integers, poll and precision are signed exponents, reference IDs are four bytes. Extensions are boxed records with a 16-bit type, a registry classification and boxed value bytes, including padding. Unknown types survive. [RFC 7822](https://www.rfc-editor.org/rfc/rfc7822.html) governs lengths and [RFC 9748](https://www.rfc-editor.org/rfc/rfc9748.html) identifies the registered types.
* `⎕ env.network std.net.ntp.Exchange sent` uses a fixed UDP endpoint. Each call opens a new socket and lets Windows choose the ephemeral source port as described in [RFC 9109](https://www.rfc-editor.org/rfc/rfc9109.html). Record the local receive time promptly. `sent std.net.ntp.Sample ⟨packet: p, received: t⟩` matches the origin and returns signed offset and delay durations. A stratum-zero response reports `kiss`.
* With a shared `⟨id,key⟩`, use `credentials std.net.ntp.Authenticate packet` and `credentials std.net.ntp.Verify bytes` for [RFC 8573](https://www.rfc-editor.org/rfc/rfc8573.html) AES-128-CMAC. Use separate 16-byte keys per association. Unsigned decoding never accepts a MAC as proof of authenticity.
* For [RFC 9769](https://www.rfc-editor.org/rfc/rfc9769.html) client/server mode keep the previous valid `⟨sent,received,packet⟩`. Use `previous std.net.ntp.Interleave previous.sent` to form the next request, then `previous std.net.ntp.InterleavedSample current`. The sample uses the corrected previous transmission or a basic-mode fallback. Symmetric peer state machines are outside this client API.

### Network Time Security

[std.net.nts](../../../../library/packages/network/time/nts.hap) implements [RFC 8915](https://www.rfc-editor.org/rfc/rfc8915.html) with AES-SIV-CMAC-256. `⎕ env.secure std.net.nts.Establish ⟨⟩` expects a TLS client grant for the key server, normally TCP port 4460. It requires the negotiated ALPN `ntske/1` and TLS key export. `KeyRequest`, `KeyResponse` and `Exporter` expose the framing and exporter inputs separately. A successful session contains `c2s`, `s2c`, boxed cookies, the negotiated server (empty means the original peer), port and algorithm. Keep keys private and respect retry backoff. The caller must authorize the matching UDP destination.

Generate a fresh 32-byte identifier and 16-byte nonce with `std.crypto.entropy.Bytes`. Use `⟨key: session.c2s, id: uid⟩ std.net.nts.Protect ⟨header: request, nonce: nonce, cookie: cookie⟩` with a 48-byte header and an unused unboxed cookie. Exchange the returned bytes through `std.net.udp.Exchange`. Call `⟨key: session.s2c, id: uid⟩ std.net.nts.Open reply` once for that outstanding request. Only use a `verified` result, match the packet to the original transmit time and save the new cookies. Discard reused IDs and failed responses. For a request, set `placeholders` to a number from 0 to 7 to reserve room for that many additional cookies. The default is zero. The response writer sends one cookie. Cookie issuance, storage and retry policy are application responsibilities.

See the [timestamp](../../../../library/tests/cases/time/timestamps.hap), [calendar](../../../../library/tests/cases/formats/calendar.hap) and [network](../../../../library/tests/cases/network/time.hap) regression cases for executable examples. <!-- checkout -->
