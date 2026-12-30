package watches

// A subscription threshold applies only to events in the same state.
type Filter struct {
	Priority int    `json:"priority" xml:"priority"`
	State    string `json:"state" xml:"state"`
}

func (f Filter) Valid() bool {
	return f.Priority >= 1 && f.Priority <= 5 && (f.State == "open" || f.State == "claimed" || f.State == "resolved")
}

func (f Filter) Matches(event Filter) bool {
	return f.State == event.State && event.Priority >= f.Priority
}
