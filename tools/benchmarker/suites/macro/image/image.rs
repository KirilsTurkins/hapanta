mod gallery {
    pub struct PgmReader<'a>(pub &'a [u8]);
    pub struct GrayFrame<'a> {
        width: usize,
        height: usize,
        pixels: &'a [u8],
    }
    pub struct LightMap {
        width: usize,
        height: usize,
        total: u32,
        levels: Vec<u32>,
    }
    #[derive(Default)]
    pub struct ContactSheet {
        width: usize,
        height: usize,
        pixels: Vec<u8>,
    }

    impl<'a> PgmReader<'a> {
        fn dimension(&mut self, delimiter: u8) -> usize {
            let mut v = 0;
            while self.0[0] != delimiter {
                v = v * 10 + (self.0[0] - b'0') as usize;
                self.0 = &self.0[1..];
            }
            self.0 = &self.0[1..];
            v
        }
        pub fn next(&mut self) -> GrayFrame<'a> {
            self.0 = &self.0[3..];
            let width = self.dimension(b' ');
            let height = self.dimension(b'\n');
            let (pixels, next) = self.0[4..].split_at(width * height);
            self.0 = next;
            GrayFrame {
                width,
                height,
                pixels,
            }
        }
    }

    impl GrayFrame<'_> {
        pub fn preview(&self) -> LightMap {
            let (w, h) = (self.width / 2, self.height / 2);
            let mut levels = Vec::with_capacity(w * h);
            let mut total = 0;
            for y in 0..h {
                for x in 0..w {
                    let p = &self.pixels[2 * (y * self.width + x)..];
                    let value = u32::from(p[0])
                        + u32::from(p[1])
                        + u32::from(p[self.width])
                        + u32::from(p[self.width + 1]);
                    levels.push(value);
                    total += value;
                }
            }
            LightMap {
                width: w,
                height: h,
                total,
                levels,
            }
        }
    }

    impl LightMap {
        fn threshold(&self, index: usize) -> u8 {
            if self.levels[index] * self.levels.len() as u32 >= self.total {
                255
            } else {
                0
            }
        }
    }

    impl ContactSheet {
        pub fn place(&mut self, slot: usize, map: LightMap) {
            if self.pixels.is_empty() {
                self.width = 4 * map.width;
                self.height = 4 * map.height;
                self.pixels.resize(self.width * self.height, 0);
            }
            let origin = (slot / 4) * map.height * self.width + (slot % 4) * map.width;
            for y in 0..map.height {
                for x in 0..map.width {
                    self.pixels[origin + y * self.width + x] = map.threshold(y * map.width + x);
                }
            }
        }
        pub fn encode(self) -> Vec<u8> {
            let mut out = format!("P5\n{} {}\n255\n", self.width, self.height).into_bytes();
            out.extend_from_slice(&self.pixels);
            out
        }
    }
}

fn image(d: &Data) -> Vec<u8> {
    let mut input = gallery::PgmReader(&d.raw);
    let mut sheet = gallery::ContactSheet::default();
    for slot in 0..16 {
        sheet.place(slot, input.next().preview())
    }
    sheet.encode()
}
