# Contacts, address books and synchronization

[Library](../../README.md) · [Guides](../README.md) · [std.contacts](../../modules.md#contacts) · [Formats packages](../../packages.md#formats)

The contact and calendar codecs process values in memory. DAV builders return complete HTTP/1.1 request bytes for the supplied authority and origin-relative target. The application handles transport, credentials, redirects, authorization policy and persistent storage. Pass the response **body** to the XML readers. Check the result tag before selecting a field. Examples below use known good inputs.

[Contact and calendar formats](../../../../library/packages/formats/organizer) · [DAV requests and responses](../../../../library/packages/web/dav) · [Calendar guide](../time/calendars.md) · [HTTP and WebDAV](../web/http.md)

## Read and convert a contact

```hapanta
"Keep a contact without a UID through JSContact 2.0" ⊨
    word ← "BEGIN:VCARD\r\nVERSION:4.0\r\nFN:Jun Chen\r\nEMAIL;PROP-ID=e1:jun@example.org\r\nEND:VCARD\r\n"
    props ← (std.contacts.vcard.Parse word).card
    node ← (std.contacts.jscontact.FromVCard props).card
    ⟨absent: ⟨⟩⟩ ≡ node std.formats.json.At "uid"
    b"\"jun@example.org\"" ≡ std.formats.json.Raw (node std.formats.json.Pointer "/emails/e1/address").found
    back ← (std.contacts.jscontact.ToVCard node).card
    ["Jun Chen"] ≡ "fn" std.contacts.vcard.Values back
```

| Module | Reader | Writer |
| --- | --- | --- |
| `std.contacts.vcard` | `Parse` reads one CRLF-terminated vCard 4.0 text and returns `card`. `ParseAll` returns `cards`. | `Format` and `FormatAll` return `formatted` text. |
| `std.contacts.jcard` | `Parse` reads one UTF-8 jCard and returns `card`. | `Write` takes one property vector and returns `bytes`. |
| `std.contacts.xcard` | `Parse` reads one UTF-8 XML document and returns `cards`. | `Write` takes a vector of boxed cards and returns `bytes`. |
| `std.contacts.jscontact` | `Parse` and `FromVCard` return a JSON cursor in `card`. | `Write` emits UTF-8 JSON in `bytes`. `ToVCard` returns a property vector in `card`. |

A vCard is an ordered vector of boxed properties between VERSION and END. Each property contains `group`, lowercase `name`, boxed `parameters` and the escaped wire `value`. Each boxed parameter has a lowercase `name` and a boxed text vector `values`. Open a box with `⊃`. `Values` finds all raw values by property name. `Components` takes an unboxed property and returns boxed lists of decoded component values. Use `std.calendar.icalendar.Escape` on individual text components before constructing a line. Formatting folds at UTF-8 scalar boundaries within 75 octets.

```hapanta
"Move a complete address book through xCard and select one jCard" ⊨
    word ← "BEGIN:VCARD\r\nVERSION:4.0\r\nFN:Lia Stone\r\nN:Stone;Lia;;;\r\nEND:VCARD\r\n"
    cards ← (std.contacts.vcard.ParseAll word , word).cards
    xml ← (std.contacts.xcard.Write cards).bytes
    first ← ⊃ (std.contacts.xcard.Parse xml).cards[0]
    json ← (std.contacts.jcard.Write first).bytes
    props ← (std.contacts.jcard.Parse json).card
    parts ← std.contacts.vcard.Components ⊃ props[1]
    ["Stone"] ≡ ⊃ parts[0]
```

The [vCard 4.0](https://www.rfc-editor.org/rfc/rfc6350.html) reader accepts traditional and extended N and ADR widths. It handles [birth and death properties](https://www.rfc-editor.org/rfc/rfc6474.html) and [RFC 9554 extensions](https://www.rfc-editor.org/rfc/rfc9554.html) including CREATED, LANGUAGE, GRAMGENDER, PRONOUNS, SOCIALPROFILE and PROP-ID. [xCard](https://www.rfc-editor.org/rfc/rfc6351.html) preserves foreign property elements through the XML property. [jCard](https://www.rfc-editor.org/rfc/rfc7095.html) represents a group as a parameter. Conversion can normalize parameter order, case, escaping, explicit default types and whitespace.

### JSContact conversion

The reader accepts [version 1.0](https://www.rfc-editor.org/rfc/rfc9553.html) with a UID and [version 2.0](https://www.rfc-editor.org/rfc/rfc9982.html) with or without one. Writing produces version 2.0. Conversion never supplies a missing UID. PROP-ID distinguishes entries within a collection such as emails. Missing or colliding property IDs can receive local keys.

The [RFC 9555 conversion](https://www.rfc-editor.org/rfc/rfc9555.html) covers names, addresses, contact methods, language preferences, organizations, titles, pronouns, dates and places, media, calendar links, notes, group members and keywords. JSCOMPS records component order and separators. Unmapped vCard properties can travel in `vCardProps`. Additional top-level JSON properties travel in JSPROP. The JSON cursor preserves source fields on direct reads and writes.

Cross-format conversion is a subset of the full mapping. Localized alternatives, phonetic variants, specialized parameters, arbitrary nested extensions and multi-valued nicknames can lose detail. Timestamp conversion assumes UTC for floating revision and creation timestamps. vCard output uses whole seconds. Keep the original data when exact fidelity matters. Validation checks structure and common value and cardinality rules. It does not enforce every schema or registered property constraint.

## Exchange calendars

```hapanta
"Exchange one calendar through jCal and xCal" ⊨
    word ← "BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//Example//EN\r\nBEGIN:VEVENT\r\nUID:u\r\nDTSTAMP:20250906T080000Z\r\nSUMMARY:Lunch\r\nEND:VEVENT\r\nEND:VCALENDAR\r\n"
    lines ← (std.calendar.icalendar.Parse word).calendar
    json ← (std.calendar.jcal.Write lines).bytes
    xml ← (std.calendar.xcal.Write (std.calendar.jcal.Parse json).calendar).bytes
    restored ← (std.calendar.xcal.Parse xml).calendar
    json ≡ (std.calendar.jcal.Write restored).bytes
```

[jCal](https://www.rfc-editor.org/rfc/rfc7265.html) and [xCal](https://www.rfc-editor.org/rfc/rfc6321.html) use the existing iCalendar line vector. Each document represents one calendar. Both support nested components, parameters, structured values, dates, periods and recurrence rules. They inherit the calendar parser's supported grammar. `std.calendar.icalendar.ParseLine` reads one unfolded content line without a group prefix or newline. `FormatLine` writes a folded line including its CRLF.

## Locate a service and query a collection

```hapanta
"Resolve an address book endpoint and build a principal request" ⊨
    query ← ⟨service: "carddav", domain: "example.org"⟩
    lookup ← (std.dav.discovery.Lookup query).lookup
    "_carddavs._tcp.example.org" ≡ lookup.owner
    endpoint ← (std.dav.discovery.Resolve query).endpoint
    bytes ← (std.dav.discovery.Principal endpoint).bytes
    request ← (std.http.v1.ParseRequest bytes).request
    "PROPFIND" ≡ request.method
    "/.well-known/carddav" ≡ request.target
```

1. Call `std.dav.discovery.Lookup` with `service` set to `"carddav"` or `"caldav"`. Use the owner and record types with the existing DNS client. TLS is the default. Explicit `tls: false` selects the cleartext service.
2. Pass the combined boxed DNS `answers` to `Resolve` along with the lookup inputs. Alternatively provide an `srv` vector of records with priority, weight, target and port, plus `txt` strings. Supply a random nonnegative integer `draw` for weighted selection. The default draw is zero. A lone dot target yields `unavailable`. The client uses the [RFC 6764](https://www.rfc-editor.org/rfc/rfc6764.html) well-known path when there is no SRV context path.
3. Apply your redirect and origin policy. Send `Principal` to the service, then to the current user's principal URL. `Home` reads one multistatus response and returns vectors of principal URLs, address book and calendar homes, user addresses, scheduling inboxes and outboxes, zone services, time zone IDs and sync tokens. Resolve relative paths against their response URL.
4. Use a collection target for reports and a member target for writes. Both take records with `authority` and `target`. The builders return `bytes`. Use `std.dav.MultiStatus` for all property outcomes or `std.dav.sync.Parse` for a projected page of resources.

| Module | Operation | Additional fields |
| --- | --- | --- |
| [CardDAV](https://www.rfc-editor.org/rfc/rfc6352.html) and [CalDAV](https://www.rfc-editor.org/rfc/rfc4791.html) | `Create` | `displayName` and optional calendar `timezone` |
| `std.dav.carddav` | `Query` | Optional `text`, `property` (default FN) and `match` (contains, equals, starts-with or ends-with) |
| `std.dav.caldav` | `Query` | Optional `component` (default VEVENT), UTC `start` and `end`, `timezone` and additional HTTP `fields` |
| Both | `Multiget` | Nonempty `hrefs` vector, optional HTTP `fields` |
| Both | `Put` | `card` with a UID or `calendar` with a single primary UID and no METHOD. Supply a quoted `etag` to replace an object. Omit it for create-only semantics. CalDAV also accepts a quoted `scheduleTag` instead of an entity tag. |
| `std.dav.caldav` | `FreeBusy` | UTC bounds in basic form, for example `20250501T120000Z` |
| `std.dav.caldav` | `Schedule` | An iTIP VFREEBUSY REQUEST in `calendar`, targeting the scheduling outbox |

For [scheduling](https://www.rfc-editor.org/rfc/rfc6638.html), `Responses` returns boxed recipient, status and calendar data records. Event invitations use implicit server scheduling on resource writes. The application manages inbox handling, scheduling conflicts and delivery policy. For [time zone references](https://www.rfc-editor.org/rfc/rfc7809.html), supply `timezone` on creation or queries. Set `fields: [std.dav.caldav.Timezones false]` to request references without embedded time zone definitions. Zone data retrieval stays with the application.

## Apply a synchronization page

```hapanta
"Apply a DAV sync page" ⊨
    spec ← ⟨authority: "example.org", target: "/book/", limit: 50⟩
    report ← (std.dav.sync.Report spec).bytes
    "REPORT" ≡ (std.http.v1.ParseRequest report).request.method
    data ← b"<multistatus xmlns='DAV:'><response><href>/book/a.vcf</href><status>HTTP/1.1 200 OK</status></response><sync-token>urn:book:2</sync-token></multistatus>"
    page ← (std.dav.sync.Parse data).page
    next ← (⟨items: [], token: ""⟩ std.dav.sync.Apply page).collection
    "urn:book:2" ≡ next.token
    "/book/a.vcf" ≡ (⊃ next.items[0]).href
```

For [WebDAV collection synchronization](https://www.rfc-editor.org/rfc/rfc6578.html), omit `token` on initial enumeration and start with empty items. Set `level` to `"1"` or `"infinite"`. Each successful page contains `changes`, `token`, `more` and `continuation`. A resource-level 404 deletes a member. A missing property leaves its resource present. A child collection with status 403 and a recognized synchronization error has a `reason` of `supported-report` or `sync-traversal-supported`. The latter calls for separate synchronization. A collection-level 507 marks a partial page. Set `href` on the local collection to have `Apply` check the continuation URL. A partial page must advance the token. Use the returned token to continue. A DAV valid-sync-token error returns `reset` and requires fresh enumeration.

`std.dav.sync.Report` requests `getetag` and `resourcetype` by default. Supply `properties` to select other names or `[]` for an empty property list. Use `std.dav.MultiStatus` for arbitrary property nodes. The sync projection retains ETags, collection markers and contact or calendar data. See [Advanced WebDAV](../web/webdav.md) for combined REPORT and Prefer handling.

`Apply` merges a token-bearing page into the supplied snapshot by exact href. It replaces the changed records and returns a new collection. Reports request entity tags and resource types. Fetch changed bodies with multiget before committing the token and local changes together. Query and multiget pages can contain `data` with restored CRLF endings. Pages without a sync token cannot advance a snapshot. The application serializes updates and reconciles concurrent edits.

[Contact regression cases](../../../../library/tests/cases/formats/contacts.hap) · [DAV regression cases](../../../../library/tests/cases/web/dav.hap) <!-- checkout -->
