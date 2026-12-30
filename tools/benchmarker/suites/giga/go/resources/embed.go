// Package resources owns the files bundled into the support desk executable.
package resources

import _ "embed"

//go:embed application.properties
var properties string

func Application() string { return properties }
