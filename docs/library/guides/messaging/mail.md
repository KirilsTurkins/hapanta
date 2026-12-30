# Email and messaging

[Library](../../README.md) · [Guides](../README.md) · [std.mail](../../modules.md#mail) · [Messaging packages](../../packages.md#messaging)

The messaging modules parse and produce protocol bytes with explicit session state. The application owns the connection, authentication policy, trust store, timeouts and retry decisions.

[Broker providers](brokers.md#provider-contracts)

[Message syntax](../../../../library/packages/messaging/mail/message) · [MIME](../../../../library/packages/messaging/mail/mime) · [Mail clients](../../../../library/packages/messaging/mail/clients) · [IRC](../../../../library/packages/messaging/irc) · [Syslog](../../../../library/packages/network/telemetry/syslog) · [Declarations](../../modules.md#stdmail) · [Transport](../network/protocols.md)

## Internet messages

A header section is an ordered vector of text records. Keep repeated fields in order. `std.mail.Fields` accepts physical header lines without the terminating CRLF pair. It unfolds continuations and lowercases field names. `std.mail.WriteFields` rejects injected newlines and folds at existing whitespace. Each physical line can have up to 998 bytes. The entire section must fit in 64 KiB. Address comments can nest up to 125 levels.

```hapanta
"Read the subject of an international message" ⊨
    input ← "Date: Fri, 21 Nov 1997 09:55:06 -0600\r\nFrom: Alice <a@example.org>\r\nSubject: Grüß dich\r\n\r\nHello"
    ⟨message: msg⟩ ↞ std.mail.Parse std.text.Utf8 input
    (msg.fields std.mail.Values "subject") ≡ ["Grüß dich"]
    msg.international
    msg.body ≡ b"Hello"
```

`std.mail.Parse` checks Date and From, single-occurrence fields and address lists. `std.mail.Write` takes `fields` and raw `body` bytes. Keep the delivery envelope separate from these headers. Remove Bcc for the appropriate recipient copies before transmission. The parser accepts modern mailbox syntax with quoted local parts, nested comments, address literals and UTF-8. It does not repair obsolete mailbox routes or determine whether a domain is deliverable.

`std.mail.Address` returns the display phrase, local part, domain, complete addr-spec and an international flag. `std.mail.Addresses` returns boxed records with a group name and vector of members. A single mailbox has an empty group name. The group `undisclosed:;` has no members. From and Sender can include groups under [RFC 6854](https://www.rfc-editor.org/rfc/rfc6854.html).

The published bases are [Internet Message Format](https://www.rfc-editor.org/rfc/rfc5322.html) and [internationalized headers](https://www.rfc-editor.org/rfc/rfc6532.html). Follow the [5322bis publication record](https://datatracker.ietf.org/doc/draft-ietf-emailcore-rfc5322bis/) before changing that baseline.

## MIME entities and attachments

Use [MIME body encodings](https://www.rfc-editor.org/rfc/rfc2045.html) to carry arbitrary bytes. The field value goes on the left of `std.mail.mime.Encode` and `std.mail.mime.Decode`.

| Encoding | Treatment |
| --- | --- |
| 7bit | Default. Check ASCII, CRLF boundaries, NUL and physical line length. |
| 8bit | Allow high bytes and check the same line and NUL constraints. |
| binary | Preserve every octet. The SMTP DATA path requires a line-oriented representation. |
| base64 | Emit lines of at most 76 characters. The MIME decoder ignores non-alphabet transport noise. |
| quoted-printable | Preserve CRLF, escape literal equals signs, nonprinting octets and whitespace, and wrap using soft breaks. |

`std.mail.mime.Parse` consumes one complete entity and returns `fields`, `media`, `encoding`, `version` and decoded `body`. Its input limit is 32 MiB. `std.mail.mime.Write` derives the encoding from the supplied fields and takes decoded body bytes. Avoid passing a body that has already been encoded. For an entire message, `std.mail.mime.Check` combines mail validation, a MIME-Version 1.0 check, transfer decoding and nested multipart and message checks. It is a structural check with the limits described here. [RFC 2049](https://www.rfc-editor.org/rfc/rfc2049.html) also discusses user-agent behavior, display and fallback responsibilities.

```hapanta
"Open a binary attachment without interpreting it as text" ⊨
    kind ← ⟨name: "Content-Type", value: "application/octet-stream"⟩
    transfer ← ⟨name: "Content-Transfer-Encoding", value: "base64"⟩
    file ← ⟨fields: [kind ⋄ transfer], body: 0u8‿255u8⟩
    ⟨bytes: data⟩ ↞ "example" std.mail.mime.Multipart [⊂ file]
    ⟨parts: parts⟩ ↞ "example" std.mail.mime.Parts data
    (⊃ parts[0]).body ≡ file.body
```

[Multipart boundaries](https://www.rfc-editor.org/rfc/rfc2046.html) are supplied without the two leading hyphens. Choose a fresh value without collisions. The reader ignores preamble and epilogue, accepts transport padding on delimiters and opens at most 1,024 children at a time. Open nested multiparts deliberately with their own boundaries. For message/rfc822 or message/global, parse the decoded child body as another Internet message. The tree check allows 32 nested levels, 1,024 descendants and 64 MiB of cumulative decoded data. Set tighter application limits for untrusted mail when needed. Sanitize display filenames before choosing a storage location.

### Encoded words and extended parameters

`"B" std.mail.mime.EncodeWord subject` produces independently decodable UTF-8 words of at most 75 octets. Use `"Q"` for mostly ASCII subjects. `std.mail.mime.DecodeWords` interprets [RFC 2047](https://www.rfc-editor.org/rfc/rfc2047.html) words in an unfolded subject or display phrase. It handles adjacent words and spaces. US-ASCII rejects non-ASCII bytes. Other declared character sets use the same decoders as `std.text.encoding`. RFC 2231 continuations join their bytes before character decoding so a split UTF-8 scalar survives. Keep encoded words out of address local parts and MIME parameters.

[Extended parameters](https://www.rfc-editor.org/rfc/rfc2231.html) carry a language tag and a charset. The parser reorders numbered segments before charset conversion. Duplicate names, missing indices and invalid escapes are errors.

```hapanta
"Reassemble a split multibyte filename" ⊨
    value ← "filename*1*=%A9.txt; filename*0*=utf-8'fr'caf%C3"
    ⟨params: p⟩ ↞ std.mail.mediatype.Parameters value
    p[0].value ≡ "café.txt"
    p[0].language ≡ "fr"
    (std.mail.mediatype.Parameters (std.mail.mediatype.FormatParameters p).value).params ≡ p
```

### Text and reports

`std.mail.mime.Text` converts a text entity using its charset. The default US-ASCII applies to text/plain. Other subtypes with no known charset return an unsupported result. This avoids applying a universal text default, in line with [RFC 6657](https://www.rfc-editor.org/rfc/rfc6657.html).

* [Format=flowed](https://www.rfc-editor.org/rfc/rfc3676.html) uses `std.mail.mime.Flowed ⟨text: s, width: 72, delSp: true⟩` and `std.mail.mime.Unflow ⟨text: wire, delSp: true⟩`. Use CRLF line endings. Quote depth and the signature separator prevent inappropriate joins.
* For [plain text fragments](https://www.rfc-editor.org/rfc/rfc5147.html), use `word std.mail.mime.Fragment "line=1,3"` to select the second and third lines. Positions are zero-based and ends exclusive. CRLF counts as one character. A single offset selects an insertion point. Optional length and MD5 hints apply to the entire UTF-8 entity, including for line selectors. Use the legacy fingerprint to detect stale selections only.
* Pass a decoded message/disposition-notification body to `std.mail.mime.Disposition`. The [MDN](https://www.rfc-editor.org/rfc/rfc8098.html) result retains Final-Recipient, action, sending mode, disposition, modifiers and the original fields. Display reports are advisory. The library never sends an automatic receipt.

### Media type registry

`std.mail.mediatype.Parse` reads a syntactically valid type, subtype and parameters. `Write` renders that record. `Lookup` distinguishes a registered entry from an unknown one and reports the naming tree, structured suffix, charset, status and RFC references when supplied by [IANA](https://www.iana.org/assignments/media-types/). The bundled snapshot dated 2026-12-23 contains 2,397 records across 11 top-level names. Unknown types can still carry valid application data.

`std.mail.mediatype.Register` is a local proposal check. Provide `name`, `encoding`, `security` and `contact`. It flags existing types, validates restricted names and identifies proposals requiring top-level review. It does not modify the snapshot or submit an application. Follow [registration procedures](https://www.rfc-editor.org/rfc/rfc4289.html), [registration trees and templates](https://www.rfc-editor.org/rfc/rfc6838.html) and [top-level guidelines](https://www.rfc-editor.org/rfc/rfc9694.html) for actual registrations.

Download the [IANA XML export](https://www.iana.org/assignments/media-types/media-types.xml) and regenerate with `hapanta run tools/publisher --grant argv --grant stdout --grant files=manage:. -- -mediatypes media-types.xml library/packages/messaging/mail/mime/registry.hap`. Review the source date, counts, status and references before accepting the update. <!-- checkout -->

## Email authentication

The [authentication package](../../../../library/packages/messaging/mail/authentication) takes a snapshot of DNS answers. Each row represents one resource record. Concatenate a TXT record's character strings before passing its value. Use lower-case absolute names without the trailing dot. Missing rows mean no data. For transient failures supply an empty value and `status: "servfail"` on the owner. Use the same row shape throughout a vector. The library never performs a DNS lookup, sends a report or opens a URL.

### A receiving pipeline

1. Preserve the message bytes including CRLF line endings. Check DKIM before modifying the message. Keep the results of every signature.
2. Evaluate SPF using the connecting IP and envelope identity. For a null reverse path use the HELO domain and an empty sender.
3. Parse the author independently with `std.mail.Parse` and `std.mail.Addresses`. Select an unambiguous RFC 5322 From domain. Reject or separately handle missing or ambiguous authors. Use locally verified results for DMARC.
4. Strip untrusted Authentication-Results claims for your own authentication services before adding your assessment. Apply local delivery policy and any reporting permissions separately.

```hapanta
"A passing envelope identity can align with a sibling author" ⊨
    spf ← [⟨kind: "TXT", name: "bounce.example.org", value: "v=spf1 ip4:192.0.2.0/24 -all"⟩]
    envelope ← ⟨domain: "bounce.example.org", sender: "return@bounce.example.org", helo: "out.example.org", ip: "192.0.2.17"⟩
    verified ← spf std.mail.spf.Evaluate envelope
    dns ← [⟨name: "_dmarc.example.org", value: "v=DMARC1; p=reject; psd=n"⟩]
    event ← ⟨author: "news.example.org", spf: verified, dkim: 0 ↑ [verified]⟩
    decision ← dns std.mail.dmarc.Evaluate event
    decision.result ≡ "pass"
    decision.organization ≡ "example.org"
    decision.disposition ≡ "none"
```

[SPF](https://www.rfc-editor.org/rfc/rfc7208.html) uses rows with `name`, `kind` and `value`. Supply TXT policy or explanation text, A and AAAA literals, MX exchange names in preference order, and PTR names at reverse owners. Normalize aliases before evaluation. `Parse` reads qualifiers, mechanisms, dual CIDR lengths and modifiers. `Evaluate` follows include and redirect with a shared ten-term limit and a two-void limit. Results include `domain`, `result` and `lookups`. A failure can carry an expanded `explanation`. Supply optional `receiver` and Unix seconds `now` for explanation macros. Treat explanation text as untrusted. [Internationalized names](https://www.rfc-editor.org/rfc/rfc8616.html) are compared as DNS A-labels. A non-ASCII sender local part prevents matching terms that interpolate it.

### DKIM and one-click list management

When signing, choose 1 to 128 header names including From. Each repeated name takes the next matching field from the bottom. Supply timestamps as nonnegative integers of at most 12 decimal digits. The resulting signed header section must fit in 64 KiB.

`selector std.mail.dkim.Query domain` builds the [selector owner](https://www.rfc-editor.org/rfc/rfc8553.html). Fetch its TXT value through a trusted resolver. `Key` accepts a base64 RSA SubjectPublicKeyInfo or a raw 32-byte Ed25519 public key and distinguishes revocation. Verification takes `⟨name, txt, now, index⟩` on the left and the original message on the right. The optional zero-based index counts DKIM-Signature fields from the top. An affirmative result includes the signing domain, header names, testing flag and unsigned body byte count. Check that count when full coverage matters. Handle malformed keys, expired signatures and lookup failures separately.

```hapanta
"A signature must cover both list headers before a consented POST" ⊨
    fields ← (std.mail.unsubscribe.Fields "https://list.example.org/remove/opaque").fields
    headers ← (std.mail.WriteFields ([⟨name: "From", value: "news@example.org"⟩] , fields)).bytes
    seed ← b"01234567890123456789012345678901"
    options ← ⟨selector: "lists", domain: "example.org", algorithm: "ed25519-sha256", key: seed, headers: "from"‿"list-unsubscribe"‿"list-unsubscribe-post"⟩
    signed ← (options std.mail.dkim.Sign headers , b"\r\n\r\nHello").signed
    txt ← "v=DKIM1; k=ed25519; p=" , std.bytes.Base64 std.crypto.Ed25519PublicKey seed
    signature ← ⟨name: signed.owner, txt: txt, now: 100⟩ std.mail.dkim.Verify signed.message
    post ← ⟨signature: signature, consent: true⟩ std.mail.unsubscribe.Request fields
    post.request.body ≡ b"List-Unsubscribe=One-Click"
    ¬ post.request.redirect
```

The example seed is public test data. Use a protected, randomly generated key in service. Signing supports [RSA-SHA256](https://www.rfc-editor.org/rfc/rfc8301.html) with unsigned big-endian `⟨n, e, p, q⟩` components and [Ed25519-SHA256](https://www.rfc-editor.org/rfc/rfc8463.html) with a 32-byte seed. Prefer RSA keys of 2048 bits or more. The provider accepts whole-byte modulus lengths from 1024 through 8192 bits and exponents up to four octets. The optional `canonical` pair defaults to `"relaxed/relaxed"`. Supply `created` and `expires` as Unix seconds. [DKIM](https://www.rfc-editor.org/rfc/rfc6376.html) consumes repeated names bottom up. Include From and every field relied on by downstream policy. `mode std.mail.dkim.Body bytes` also exposes simple and relaxed body canonicalization.

Use the fields from the same verified message for [one-click unsubscribe](https://www.rfc-editor.org/rfc/rfc8058.html). Generate a recipient-specific unguessable URL. Require user action. Send only the returned HTTPS form body and media type, without credentials, cookies or redirects. Apply your outbound network policy before connecting.

### DMARC discovery and alignment

[DMARC](https://www.rfc-editor.org/rfc/rfc9989.html) uses a DNS tree walk. `Queries` lists the possible owners, starting at the author and continuing through at most seven parents. `dns std.mail.dmarc.Discover author` returns the policy domain separately from the organizational domain. A `psd=n` record terminates at the organization. A parent marked `psd=y` puts the boundary one label below the public suffix. Multiple DMARC records at one owner are discarded. A lookup error returns `⟨temperror: owner⟩`. Do not substitute an empty RRset on timeout.

`Evaluate` accepts one MAIL FROM assessment and a vector of DKIM assessments with `domain` and `result`. Pass `nonexistent: true` only with evidence that the author domain itself does not exist. Use `np` for that case, `sp` for subdomains and `p` for the policy domain. Strict alignment compares full domains and can skip organization discovery. A single aligned pass suffices. Testing mode `t=y` lowers reject to quarantine and quarantine to none. `requested` records the published preference and `disposition` the proposed action. No applicable record yields `result: "none"`.

### Received claims and SMTP errors

[Authentication-Results](https://www.rfc-editor.org/rfc/rfc8601.html) consumes one unfolded field value. `Parse` returns a service identifier, optional version and an ordered vector of boxed methods. Unbox a method with `⊃` to read its result and name/value properties. `Write` produces an unfolded value. `services std.mail.authresults.Remove fields` removes local claims at ingress. Parsing a claim does not establish trust. `std.mail.smtp.AuthStatus` maps [enhanced codes](https://www.rfc-editor.org/rfc/rfc7372.html) 5.7.20 through 5.7.26 and 4.7.24 to SMTP reply bytes.

## DMARC reports

[Aggregate reports](https://www.rfc-editor.org/rfc/rfc9990.html) use the DMARC 2.0 XML namespace. `std.mail.aggregate.Parse` and `Write` exchange report metadata, an epoch-second interval, a published policy and boxed rows. Each row keeps the evaluated alignment outcomes separate from raw signature and envelope results. Optional override reasons carry a kind and comment. Unknown XML extensions are ignored. `Compress` outputs gzip and `Read` accepts XML or gzip with a 16 MiB expansion limit. Keep the same report ID and filename on retries.

```hapanta
"An external report consumer grants its own address" ⊨
    dns ← [⟨name: "example.org._report._dmarc.reports.example", value: "v=DMARC1"⟩]
    p ← (std.mail.dmarc.Parse "v=DMARC1; p=reject; rua=mailto:r@reports.example").policy
    request ← ⟨kind: "rua", domain: "example.org", policy: p⟩
    (dns std.mail.dmarc.Destinations request).addresses ≡ ["r@reports.example"]
```

`Authorize` checks a single destination domain. `Destinations` selects ordered mailboxes for `rua` or `ruf`, ignoring unsupported URI schemes. External grants can override addresses only at the same host. `receiver std.mail.aggregate.Attachment report` produces the subject, filename and MIME entity. Wrap the entity with `std.mail.mime.Multipart`, construct a message and authenticate it with an aligned identity before sending.

[Failure reports](https://www.rfc-editor.org/rfc/rfc9991.html) can disclose personal information. `policy std.mail.failure.Requested event` needs authorization, remaining quota, alignment flags and individual failure flags. Public suffix policies require an explicit agreement. `Write` accepts a checked assessment and deliberately redacted header fields. Supply DKIM domain, identity and selector or SPF DNS evidence for those failures. `Parse` returns untrusted ARF fields and the evidence entity.

The [mail cases](../../../../library/tests/cases/messaging/mailauth.hap) include complete report values and malformed-input tests. <!-- checkout -->

## Delivery policy and TLS reports

[Strict transport security](https://www.rfc-editor.org/rfc/rfc8461.html) discovery returns the DNS owner and fixed HTTPS URL. Fetch a single valid TXT record and authenticate the HTTPS response against that URL. Keep a separate cache per domain. `Parse` takes the TXT and policy strings. `cache std.mail.mtasts.Refresh fetch` retains an unexpired policy after a failed refresh. `policy std.mail.mtasts.Apply delivery` checks the MX, STARTTLS availability and the TLS peer validation supplied by the caller. A wildcard covers one label.

```hapanta
"Keep enforcing a live policy during an HTTPS outage" ⊨
    fetch ← ⟨trusted: true, now: 1, txt: "v=STSv1; id=7", policy: "version: STSv1\r\nmode: enforce\r\nmx: *.example.org\r\nmax_age: 60\r\n"⟩
    cache ← ⟨expires: 0⟩ std.mail.mtasts.Refresh fetch
    current ← cache std.mail.mtasts.Refresh ⟨trusted: false, now: 20⟩
    decision ← current.policy std.mail.mtasts.Apply ⟨mx: "in.example.org", starttls: false, valid: false⟩
    ¬ decision.deliver
    decision.failure ≡ "starttls-not-supported"
```

For [TLS reporting](https://www.rfc-editor.org/rfc/rfc8460.html), pass a TXT value from `_smtp._tls.<domain>` to `std.mail.tlsrpt.Record`. The supported destinations are mailto and HTTPS. `Write` encodes report identity, dates, per-policy success and failure totals and failure counts by category. `Parse` retains the policy JSON cursors so optional detail can be queried with `std.formats.json.At`.

## Mail sessions

Use one state per connection. Write returned bytes exactly once. Buffer incoming octets until a response is complete. An incomplete result consumes nothing. On success save the new state and feed the reply's remaining bytes into the next read. A sequence error means the command is illegal in the current phase. Keep passwords and message contents out of logs.

### SMTP and submission

[SMTP](https://www.rfc-editor.org/rfc/rfc5321.html) and [message submission](https://www.rfc-editor.org/rfc/rfc6409.html) share a command grammar. Select the service first. The [5321bis draft](https://datatracker.ietf.org/doc/draft-ietf-emailcore-rfc5321bis/) is tracked separately from the published baseline.

| Input to `std.mail.submission.Plan` | Port | Transport |
| --- | ---: | --- |
| submissions | 465 | TLS before the greeting |
| submission | 587 | STARTTLS after EHLO |
| imaps / imap | 993 / 143 | Implicit TLS / STARTTLS |
| pop3s / pop3 | 995 / 110 | Implicit TLS / STLS |

Use [TLS for mail submission and access](https://www.rfc-editor.org/rfc/rfc8314.html) with the [updated minimum version](https://www.rfc-editor.org/rfc/rfc8997.html). The application must verify the server certificate and hostname. Only report verified TLS evidence from an actual successful handshake. A boolean in the state API cannot verify a peer.

```hapanta
"Negotiate submission without forwarding credentials in cleartext" ⊨
    start ← std.mail.smtp.Start ⟨requireTLS: true⟩
    greeting ← start std.mail.smtp.Receive b"220 mail.example.org ready\r\n"
    command ← greeting.state std.mail.smtp.Send ⟨verb: "EHLO", argument: "client.example.org"⟩
    command.bytes ≡ b"EHLO client.example.org\r\n"
    reply ← command.state std.mail.smtp.Receive b"250-mail.example.org\r\n250 STARTTLS\r\n"
    (reply.state std.mail.smtp.Send ⟨verb: "STARTTLS"⟩).bytes ≡ b"STARTTLS\r\n"
```

1. On port 465 start with `implicit: true` and call `state std.mail.smtp.Secured tls` before reading the greeting. For port 587 require TLS, issue STARTTLS and wait for 220. After the handshake, supply a record with verified and version fields. Issue EHLO again because pre-upgrade capabilities are discarded.
2. Use `Send` and `Receive` for one command at a time. Authentication challenges require application-supplied SASL responses. `std.mail.smtp.Command` and `std.mail.smtp.Reply` are lower-level framing operations.
3. For MAIL and RCPT pass `address` without angle brackets. The empty MAIL address is the null reverse path. Use `params: "SMTPUTF8"‿"BODY=8BITMIME"` only after capability negotiation. [SMTPUTF8](https://www.rfc-editor.org/rfc/rfc6531.html) covers envelope and header internationalization. The body transport is negotiated separately.
4. Send DATA after an accepted recipient. Wait for 354 before sending a BODY operation with the message bytes. `std.mail.smtp.Data` and `Unstuff` handle dot transparency and the final terminator. Check the final response before marking delivery successful. [RFC 7504](https://www.rfc-editor.org/rfc/rfc7504.html) distinguishes the host refusal 521 from the recipient domain refusal 556.

### IMAP4rev2 and POP3

[IMAP4rev2](https://www.rfc-editor.org/rfc/rfc9051.html) uses tags to match responses. `std.mail.imap.Read` returns the status or response kind, optional message number, lines, boxed literals and unconsumed octets. `Sequence` reads up to 64 KiB without expanding ranges. Zero represents the wildcard. One response can carry up to 128 literals totalling 16 MiB. Only literal8 permits NUL bytes. `Mailbox` quotes UTF-8 directly. The state API supports one pending command, unsolicited EXISTS and EXPUNGE updates, IDLE/DONE, SELECT/EXAMINE and synchronizing literals. An APPEND continuation is released only after the server's plus response. The application interprets command-specific FETCH, SEARCH and LIST data.

[POP3](https://www.rfc-editor.org/rfc/rfc1939.html) uses `true std.mail.pop3.Read data` for multiline responses. The client tracks [capabilities](https://www.rfc-editor.org/rfc/rfc2449.html), USER/PASS, transaction and UPDATE. DELE marks an item, RSET clears pending marks and successful QUIT commits them. A failed or interrupted session gives no confirmation of deletion. See also [the POP3 interoperability notes](https://www.rfc-editor.org/rfc/rfc1957.html). `std.mail.pop3.Discover` takes resolved [SRV service records](https://www.rfc-editor.org/rfc/rfc6186.html) with service, target, priority and port. It prefers implicit TLS and expects the resolver to order equally weighted choices.

For both retrieval protocols initialize `Start` with verified `tls` evidence when using implicit TLS. After a successful explicit upgrade pass `⟨verb: "SECURED", tls: evidence⟩` to `Send`. This is a local transition and emits no command.

Use the literal length to delimit a FETCH body. Data following that literal can continue the same response, so reading through the first newline alone would truncate it.

```hapanta
"Keep IMAP literals and POP3 multiline replies separate from the next command" ⊨
    wire ← b"* 4 FETCH (BODY[] {4}\r\nx\r\ny)\r\nA2 OK\r\n"
    ⟨reply: reply⟩ ↞ std.mail.imap.Read wire
    (⊃ reply.literals[0]) ≡ b"x\r\ny"
    reply.rest ≡ b"A2 OK\r\n"
    ⟨reply: pop⟩ ↞ true std.mail.pop3.Read b"+OK data\r\n..leading\r\n.\r\nnext"
    pop.body ≡ b".leading\r\n"
    pop.rest ≡ b"next"
```

An IMAP command record has `tag`, `verb` and an optional `argument`. Assemble the argument from validated protocol tokens. For APPEND, supply the mailbox as the argument and up to 16 MiB of NUL-free message bytes as `literal`. The client state keeps the continuation until the server permits transmission. POP3 uses `verb` with an optional `argument`. For RETR, pass the decimal message number. Use the resulting reply body directly with `std.mail.Parse`.

## JMAP

Use [JMAP core](https://www.rfc-editor.org/rfc/rfc8620) to exchange ordered calls. The [mail methods](https://www.rfc-editor.org/rfc/rfc8621), [blob methods](https://www.rfc-editor.org/rfc/rfc9404) and [sharing methods](https://www.rfc-editor.org/rfc/rfc9670) all accept the same invocation shape. Pass an object cursor as `arguments` so JSON null, result references and vendor properties survive transport.

```hapanta
"Fetch one mailbox in a JMAP batch" ⊨
    bytes ← std.formats.json.Encode ⟨accountId: "work", ids: ["inbox"]⟩
    ⟨parsed: args⟩ ↞ std.formats.json.Parse bytes
    ⟨call: get⟩ ↞ std.jmap.mail.Call ⟨name: "Mailbox/get", arguments: args, id: "m"⟩
    ⟨bytes: body⟩ ↞ std.jmap.Request ⟨calls: [get]⟩
    ⟨request: decoded⟩ ↞ std.jmap.Parse body
    decoded.calls[0].name ≡ "Mailbox/get"
    decoded.using ≡ "urn:ietf:params:jmap:core"‿"urn:ietf:params:jmap:mail"
```

See the [JMAP cases](../../../../library/tests/cases/messaging/jmap.hap) and [TLS exchange fixture](../../../../library/tests/fixtures/messaging/jmap.hap) for complete requests. <!-- checkout -->

### Transport and state

1. Pass an HTTPS origin to `std.jmap.client.Discover`. Give the resulting request, a bearer token and a byte limit to `⎕ env.exchange std.jmap.client.Exchange ⟨request: request, token: token, maxBytes: 65536⟩`. Bind the exchange grant to a trusted authority. The client refuses authority changes and returns redirect statuses to the caller.
2. Pass the decoded `session` with `calls` to `std.jmap.Request` for capability, account and size checks. The optional `createdIds` is an object cursor. Supply additional capability names with `using`, for example `["urn:ietf:params:jmap:mail"]` when looking up Email references in a blob-only batch. Prepare the resulting bytes with `session std.jmap.client.Plan ⟨kind: "api", bytes: body⟩` and exchange the request. HTTP problems, request problems and method errors are distinct. Inspect each method response, including implicit responses with the same id.
3. For a server adapter, use `std.jmap.Parse` to read triples, `responses std.jmap.Resolve arguments` to substitute result references to earlier responses, and `std.jmap.Reply` with `responses` and `sessionState` to serialize results. `node std.jmap.Patch patch` checks object paths and returns a fresh cursor. Enforce type-specific defaults, rights and read-only fields before committing.
4. Feed a changes cursor to `state std.jmap.Changes delta` or `⟨ids: ids, state: state⟩ std.jmap.QueryChanges delta`. Commit the returned state after applying the page. Repeat while `more` is true. Fetch a fresh query if the states disagree. `std.jmap.StateChange` takes the JSON payload of a push event. For a bounded stream, use `kind: "events"` with `types: "*"`, `closeafter: "state"` and `ping: "0"`. `std.jmap.client.Events` reads complete state and ping records and returns boxed events and the last id. The caller handles reconnects and subscription lifetimes.

### Mail, blobs and sharing

- `std.jmap.mail.Draft` takes `from` and `to` address strings, `subject`, `body` and `mailboxIds`. It returns a plain-text Email cursor for creation. For an existing message, pass its original `bytes`, uploaded `blobId` and `mailboxIds` to `std.jmap.mail.Import`. The caller binds the receipt to the uploaded bytes. `std.jmap.mail.Submit` prepares an EmailSubmission/set call for a saved draft using `accountId`, `identityId`, `emailId`, `draftsId`, `sentId` and the invocation `id`. Its success patch removes the draft flag and moves the message to Sent. `Mailbox` and `Email` read projections containing counts and rights, or ids, size, memberships and keywords, respectively.
- Plan an HTTP upload with `kind: "upload"`, `accountId`, `bytes` and an optional media `type`. Parse the returned bytes with `std.jmap.blob.Receipt`. For downloads use `kind: "download"`, `accountId`, `blobId`, `name` and `type`. For inline uploads, `std.jmap.blob.Source` selects UTF-8 or base64. Pass a vector of records containing `id` and boxed `bytes` to `store std.jmap.blob.Assemble spec`. Supply a JSON array cursor as `spec.data` and enforce `maxDataSources` and `maxSizeBlobSet`. Resolve creation references before assembly.
- `bytes std.jmap.blob.Read spec` takes `id`, `properties` and optional byte `offset` and `length`. SHA-256 and SHA-512 cover just the selected octets. `rows std.jmap.blob.Lookup spec` uses visible `blobId`, `typeName`, `id` relations and requested `ids`, `typeNames` and `supportedTypeNames`. Supply only types negotiated for the account.
- `session std.jmap.sharing.Owner accountId` resolves the principal directory. `Principal` and `Notification` validate full object cursors. Apply a PatchObject to an authorized `shareWith` map using `⟨ownerId: owner.principalId, shareWith: map⟩ std.jmap.sharing.Share patch`. Replacing a principal's rights grants access, and a null entry revokes it. The owner has implicit rights. Revoking the final grant returns JSON null. The application supplies the permission vocabulary and determines who may administer the object.

These helpers provide wire codecs and client-side operations. Method builders check the method family and common argument shapes. A service still needs its own schema checks, account policy, search engine, durable state, blob store and mail delivery.

## Syslog

[Syslog](https://www.rfc-editor.org/rfc/rfc5424.html) version 1 messages contain a priority, timestamp or NILVALUE, header identifiers, structured data and an optional byte message. `std.net.syslog.Parse` separates message presence from content and retains the UTF-8 BOM decision. Each boxed element contains an ID and ordered parameter list. `Write` escapes quotes, backslashes and closing brackets and checks its output. See [telemetry and observability](../network/telemetry.md) for framed TLS streams and UDP datagrams.

```hapanta
"Read priority and opaque message data" ⊨
    wire ← b"<165>1 - host service 42 ID47 - ready"
    ⟨message: event⟩ ↞ std.net.syslog.Parse wire
    (event.facility std.net.syslog.Priority event.severity).priority = 165
    (std.net.syslog.Write event).bytes ≡ wire
```

## IRC

The [client protocol](https://www.rfc-editor.org/rfc/rfc2812.html) codec reads a 512-octet CRLF-terminated message with an optional prefix and up to 15 parameters. Use `std.net.irc.Fold` for IRC-specific equality. `Channel` checks local, safe and modeless channel names.

The session model follows the [server tree](https://www.rfc-editor.org/rfc/rfc2810.html), [channel management](https://www.rfc-editor.org/rfc/rfc2811.html) and [server protocol](https://www.rfc-editor.org/rfc/rfc2813.html). Begin with `std.net.irc.Start "root.example"`. Pass parsed messages to `Receive` with a trusted local nick or authenticated source server. Introduce links with SERVER and users with NICK. JOIN, PART, TOPIC, KICK and single changes of the n, t, m, o and v modes update channel state. `Route` returns local users and unique outbound links. SQUIT removes a disconnected subtree. The caller handles registration credentials, link synchronization, numeric replies and unsupported extensions.

The event record contains the parsed `message`. Bind `nick` only after local registration, or set `source` to an authenticated direct server link. Never accept these two values from arbitrary client text.

```hapanta
"Track local channel membership" ⊨
    root ← std.net.irc.Start "irc.example"
    alice ← root std.net.irc.Receive std.net.irc.Read b"NICK Alice\r\n"
    join ← std.net.irc.Read b"JOIN #Discuss\r\n"
    room ← alice.state std.net.irc.Receive join ∪ ⟨nick: "alice"⟩
    room.state.members[0].operator
    (room.state std.net.irc.Route ⟨target: "#discuss"⟩).local ≡ ["alice"]
```

## Implementation boundaries

* The mail parsers support modern syntax and the character sets above. Use an explicit converter for other declared character sets. Keep opaque attachments as bytes.
* SMTP supports a sequential envelope, DATA, AUTH challenge exchanges and STARTTLS. The caller implements the SASL mechanism. Pipelining and chunked BDAT delivery require additional handling.
* IMAP supports one outstanding tag, protocol-line parsing and counted binary data. Command-specific response interpretation remains with the application. POP3 implements USER/PASS over verified TLS and multi-line reads. It leaves extension-specific authentication to the caller.
* IRC session processing covers trusted introductions, fanout and the listed channel modes. It does not implement a complete network daemon or all server commands.

[Mail tests](../../../../library/tests/cases/messaging/mime.hap) · [Session tests](../../../../library/tests/cases/messaging/clients.hap) · [Go interoperability checks](../../../../compiler/tests/app/messaging_test.go) <!-- checkout -->
