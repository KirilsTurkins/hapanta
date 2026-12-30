package controller

import (
	"encoding/json"
	"errors"
	"net/http"

	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/codec"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain"
)

type response struct {
	status int
	body   any
}

type session struct {
	Token string `json:"token" xml:"token"`
}
type problem struct {
	Error string `json:"error" xml:"error"`
}
type matches struct {
	IDs []int `json:"ids" xml:"ids>id"`
}

var statusCodes = map[domain.Failure]int{
	domain.Invalid:            http.StatusBadRequest,
	domain.Denied:             http.StatusUnauthorized,
	domain.Forbidden:          http.StatusForbidden,
	domain.Missing:            http.StatusNotFound,
	domain.Method:             http.StatusMethodNotAllowed,
	domain.Unacceptable:       http.StatusNotAcceptable,
	domain.Media:              http.StatusUnsupportedMediaType,
	domain.DuplicateTicket:    http.StatusConflict,
	domain.DuplicateOperation: http.StatusConflict,
	domain.InvalidState:       http.StatusConflict,
	domain.WatchLimit:         http.StatusConflict,
	domain.Stale:              http.StatusConflict,
	domain.Storage:            http.StatusInternalServerError,
}

func reject(err error) response {
	var code domain.Failure
	if !errors.As(err, &code) || statusCodes[code] == 0 {
		code = domain.Storage
	}
	return response{statusCodes[code], problem{string(code)}}
}

func reply(status int, value any, err error) response {
	if err != nil {
		return reject(err)
	}
	return response{status, value}
}

func (r response) write(w http.ResponseWriter, media string) {
	var body []byte
	var err error
	if media == xmlType {
		body, err = codec.XML("response", r.body)
	} else {
		body, err = json.Marshal(r.body)
	}
	if err != nil {
		panic(err)
	}
	w.Header().Set("Content-Type", media)
	if r.status == http.StatusUnauthorized {
		w.Header().Set("WWW-Authenticate", `Bearer realm="desk"`)
	}
	w.WriteHeader(r.status)
	w.Write(body)
}
