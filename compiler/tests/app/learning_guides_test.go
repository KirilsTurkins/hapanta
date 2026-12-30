package app

import (
	"strings"
	"testing"
)

// Every listing has one self-contained check. Each guide can also run
// as one file without conflicts between example-local definitions.
func TestLearningGuides(t *testing.T) {
	env := installed(t)
	for _, guide := range []string{"math/autodiff", "ml/evaluation", "ml/models", "ml/training", "formats/models"} {
		t.Run(guide, func(t *testing.T) {
			blocks := guideListings(t, env.libraryGuide(guide+".md"))
			path := env.write(t, strings.Join(blocks, "\n\n"))
			for _, mode := range bothModes {
				env.test(t, path, len(blocks), mode...)
			}
		})
	}
}
