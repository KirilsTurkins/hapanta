package app

import (
	"bytes"
	"image"
	"image/color"
	"image/png"
	"path/filepath"
	"testing"
)

// Exercise the actual drawing and encoding packages, including the last
// full-frame BGRA conversion. The file write is outside the marked work.
func TestDeviceScene(t *testing.T) {
	source := filepath.Join("testdata", "scene.hap")
	render := func(cmd command, mode string) ([]byte, string) {
		t.Helper()
		dir := t.TempDir()
		out := cmd.execute(t, tool(t), "run", source, "--grant", "files=replace:"+dir, mode)
		return read(t, filepath.Join(dir, "scene.png")), string(out.stderr)
	}
	reference, cpu := render(command{env: []string{"HAPANTA_GPU=off"}}, "--gpu-trace")
	excludeText(t, cpu, " executed lanes=")
	frame, err := png.Decode(bytes.NewReader(reference))
	if err != nil {
		t.Fatal(err)
	}
	if frame.Bounds() != image.Rect(0, 0, 384, 240) {
		t.Fatalf("unexpected viewport %v", frame.Bounds())
	}
	for p, want := range map[image.Point]color.NRGBA{
		{0, 0}:     {135, 82, 139, 255},  // sky
		{254, 73}:  {255, 241, 187, 255}, // sun
		{102, 45}:  {255, 226, 186, 255}, // snow
		{171, 165}: {255, 241, 187, 255}, // sail
		{183, 174}: {19, 39, 64, 255},    // mast
		{0, 239}:   {19, 39, 64, 255},    // shore
		{192, 239}: {40, 74, 110, 255},   // lake
	} {
		got := color.NRGBAModel.Convert(frame.At(p.X, p.Y)).(color.NRGBA)
		if got != want {
			t.Errorf("pixel %v = %v, want %v", p, got, want)
		}
	}

	name := deviceName(run(t, "explain", source, "--grant", "files=replace:"+t.TempDir()))
	if name == "" {
		return
	}
	for _, mode := range []string{"--gpu-trace", "--gpu-probe"} {
		pixels, trace := render(command{}, mode)
		if !bytes.Equal(reference, pixels) {
			t.Fatalf("%s on %s changed the encoded image", mode, name)
		}
		if mode == "--gpu-probe" {
			requireText(t, trace, name+" executed lanes=92160 arity=1", "arity=4 status=0")
		} else {
			// Different hosts can reasonably choose different winners.
			requireText(t, trace, "selected lanes=92160 arity=1 vectors=1 chunks=1 bytes=737280")
		}
	}
}
