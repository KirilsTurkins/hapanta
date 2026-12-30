package qualification

import "math/rand"

type memorySnapshot struct{ WorkingSet, Private, PeakWorkingSet uint64 }

var releaseModes = [4]string{"snapshot", "source-host", "release-host", "installed"}

type releaseMark struct {
	Round        int
	Order, Calls int
	Mode         string
	Ticks, Hz    int64
	Cycles       uint64
	Refresh      bool
}
type releaseTrial struct {
	Case, Family, Size, Start, Finish, Input, ExpectedData string
	N, Overlap                                             int
	Expected                                               int64
	Load                                                   *float64
	WarmCalls                                              []int
	ReadyNS, LaunchNS                                      [4]int64
	ReadyCycles                                            [4]uint64
	WarmMemory, FinalMemory                                [4]memorySnapshot
	Marks                                                  []releaseMark
}

// In every four rounds, each binary gets each position once and
// follows every other binary once. Randomize labels and row order.
func releaseOrder(seed int64, rounds int) [][]int {
	if rounds <= 0 || rounds%4 != 0 {
		panic("expected full groups of four rotations")
	}
	r := rand.New(rand.NewSource(seed))
	var rows [][]int
	for len(rows) < rounds {
		p := r.Perm(4)
		for _, base := range r.Perm(4) {
			row := make([]int, 0, 4)
			for _, offset := range []int{0, 1, 3, 2} {
				row = append(row, p[(base+offset)%4])
			}
			rows = append(rows, row)
		}
	}
	return rows
}
