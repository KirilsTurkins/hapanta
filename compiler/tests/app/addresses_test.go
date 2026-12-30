package app

import (
	"encoding/hex"
	"fmt"
	"math/rand"
	"net/netip"
	"strings"
	"testing"
)

const addressApp = `Report ⟨invalid: _⟩ ← "invalid"
Report ⟨address: value⟩ ←
    word ← std.net.FormatAddress value
    ⟨address: value⟩ ≢ std.net.ParseAddress word : "failed round trip"
    "|" std.text.Join value.family‿(std.bytes.Hex value.bytes)‿word
Evaluate line ← Report std.net.ParseAddress line
`

func TestAddresses(t *testing.T) {
	cases := []string{"", "127.1", "127.0.0.1", "0.0.0.0", "255.255.255.255", "255.256.0.0", "000.0.0.0", "01.0.0.0", "1.2.3.4:80", "::", ":::", "::0", "::1", "1::", "::0:", "::01:2", "::a::b", "1:2:3:4:5:6:7::8", "1:2:3:4:5:6:7::", "1:2:3:4:5:6::7", "::12345", "::ffff:0.0.0.0", "::ffff:192.0.2.1", "::1.2.3.4", "::1.2.03.4", "2001:D:B:1::", "fe80::1%12", "fe80::1%", "[::1]", "::ffff:127.0.0.1:8080", "０::", "::\x00", "::1 ", " ::1", "1:2:3:4:1.2.3.4::", "😃1.2.3.4", strings.Repeat(":", 46)}
	rng := rand.New(rand.NewSource(21487))
	for i := 0; i < 128; i++ {
		var data [16]byte
		_, _ = rng.Read(data[:])
		for j := 0; j < 16; j += 2 {
			if rng.Intn(3) == 0 {
				data[j], data[j+1] = 0, 0
			}
		}
		ip := netip.AddrFrom16(data)
		v4 := netip.AddrFrom4([4]byte(data[12:]))
		short := ip.String()
		if i < 8 {
			// A tied pair of zero runs chooses the earliest one.
			cases = append(cases, fmt.Sprintf("0:0:%x:0:0:%x:0:%x", i+1, 2*i+1, i+5))
		}
		fields := strings.Split(ip.StringExpanded(), ":")
		mixed := strings.Join(fields[:6], ":") + ":" + v4.String()
		cases = append(cases, short, strings.ToUpper(ip.StringExpanded()), mixed, v4.String(), "::ffff:"+v4.String(), short+":", ":"+short)
		if i < 32 {
			for group := 0; group < 8; group++ {
				cases = append(cases, strings.Join(fields[:group], ":")+"::"+strings.Join(fields[group+1:], ":"))
			}
		}
	}
	chars := []rune("0123.4::5-+xgÜ")
	for i := 0; i < 512; i++ {
		x := make([]rune, rng.Intn(20))
		for j := range x {
			x[j] = chars[rng.Intn(len(chars))]
		}
		cases = append(cases, string(x))
	}
	var expected []string
	for _, s := range cases {
		ip, err := netip.ParseAddr(s)
		if err != nil || ip.Zone() != "" {
			expected = append(expected, "invalid")
			continue
		}
		family := "ipv6"
		if ip.Is4() {
			family = "ipv4"
		}
		expected = append(expected, strings.Join([]string{family, hex.EncodeToString(ip.AsSlice()), ip.String()}, "|"))
	}
	ir := checkLineApplication(t, addressApp, cases, expected)
	excludeText(t, ir, "hp_std_net_ParseAddress")
	requireText(t, ir, "hp_decode_digits", "hp_byte_query")
	t.Logf("%d address literals, packed bytes and canonical spellings", len(cases))
}
