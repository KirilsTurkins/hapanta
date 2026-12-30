//go:build ignore

package main

import (
	"bytes"
	"fmt"
	"strconv"
)

type logReader struct{ data []byte }
type logEvent struct {
	severity byte
	id       int
	message  []byte
}
type retryIndex [20000]bool
type logStats struct{ kept, filtered, duplicates int }
type eventGateway struct {
	seen  retryIndex
	stats logStats
}
type eventWriter struct{ data []byte }

func (r *logReader) next() logEvent {
	end := bytes.IndexByte(r.data, '\n')
	row := r.data[:end]
	r.data = r.data[end+1:]
	id := 0
	for _, c := range row[2:6] {
		id = id*10 + int(c-'0')
	}
	return logEvent{row[0], id, row[7:]}
}

func (idx *retryIndex) first(e logEvent) bool {
	key := e.id
	if e.severity == 'E' {
		key += 10000
	}
	if idx[key] {
		return false
	}
	idx[key] = true
	return true
}

func (w *eventWriter) redact(text []byte) {
	for _, c := range text {
		switch {
		case c >= '0' && c <= '9':
			c = '*'
		case c == '\t':
			w.data = append(w.data, '\\')
			c = 't'
		case c == '\\' || c == '"':
			w.data = append(w.data, '\\')
		}
		w.data = append(w.data, c)
	}
}

func (w *eventWriter) write(e logEvent) {
	w.data = append(w.data, `{"id":`...)
	w.data = strconv.AppendInt(w.data, int64(e.id), 10)
	w.data = append(w.data, `,"level":"`...)
	w.data = append(w.data, e.severity)
	w.data = append(w.data, `","msg":"`...)
	w.redact(e.message)
	w.data = append(w.data, "\"}\n"...)
}

func (w *eventWriter) finish(stats logStats) []byte {
	return fmt.Appendf(w.data, "{\"kept\":%d,\"filtered\":%d,\"duplicates\":%d}\n", stats.kept, stats.filtered, stats.duplicates)
}

func (g *eventGateway) publish(r logReader) []byte {
	var out eventWriter
	for len(r.data) > 0 {
		e := r.next()
		switch {
		case e.severity != 'W' && e.severity != 'E':
			g.stats.filtered++
		case !g.seen.first(e):
			g.stats.duplicates++
		default:
			out.write(e)
			g.stats.kept++
		}
	}
	return out.finish(g.stats)
}

func serialization(d *Data) []byte {
	var gateway eventGateway
	return gateway.publish(logReader{d.raw})
}
