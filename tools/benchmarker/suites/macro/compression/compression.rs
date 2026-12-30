mod backup {
    struct BlockCodec;
    impl BlockCodec {
        fn encode(out: &mut Vec<u8>, data: &[u8]) {
            let mut pairs = [0; 256];
            let (mut i, mut used) = (0, 0);
            while i < data.len() {
                let mut end = i + 1;
                while end < data.len() && data[end] == data[i] {
                    end += 1;
                }
                pairs[used] = (end - i) as u8;
                pairs[used + 1] = data[i];
                used += 2;
                i = end;
            }
            if used < 128 {
                out.push((used / 2) as u8);
                out.extend_from_slice(&pairs[..used]);
            } else {
                out.push(0);
                out.extend_from_slice(data);
            }
        }
        fn decode<'a>(src: &'a [u8], dst: &mut [u8]) -> &'a [u8] {
            let count = src[0] as usize;
            if count == 0 {
                dst.copy_from_slice(&src[1..129]);
                return &src[129..];
            }
            let mut pos = 0;
            for pair in src[1..1 + count * 2].chunks_exact(2) {
                let end = pos + pair[0] as usize;
                dst[pos..end].fill(pair[1]);
                pos = end;
            }
            assert_eq!(pos, 128);
            &src[1 + 2 * count..]
        }
    }

    pub struct Writer {
        file: Vec<u8>,
        base: usize,
        entry: usize,
    }
    impl Writer {
        pub fn new(count: usize) -> Self {
            let base = 6 + 4 * (count + 1);
            let mut file = vec![0; base];
            file[..4].copy_from_slice(b"HPA2");
            file[4..6].copy_from_slice(&(count as u16).to_le_bytes());
            Self {
                file,
                base,
                entry: 10,
            }
        }
        pub fn add(&mut self, source: &[u8]) {
            for block in source.chunks_exact(128) {
                BlockCodec::encode(&mut self.file, block);
            }
            let end = (self.file.len() - self.base) as u32;
            self.file[self.entry..self.entry + 4].copy_from_slice(&end.to_le_bytes());
            self.entry += 4;
        }
        pub fn finish(self) -> Vec<u8> {
            self.file
        }
    }

    pub struct Reader<'a> {
        index: &'a [u8],
        payload: &'a [u8],
    }
    impl<'a> Reader<'a> {
        pub fn open(file: &'a [u8]) -> Self {
            assert_eq!(&file[..4], b"HPA2");
            let count = u16::from_le_bytes([file[4], file[5]]) as usize;
            let (index, payload) = file[6..].split_at(4 * (count + 1));
            Self { index, payload }
        }
        pub fn count(&self) -> usize {
            self.index.len() / 4 - 1
        }
        fn offset(&self, id: usize) -> usize {
            u32::from_le_bytes(self.index[4 * id..4 * id + 4].try_into().unwrap()) as usize
        }
        pub fn restore(&self, id: usize) -> [u8; 1024] {
            let mut input = &self.payload[self.offset(id)..self.offset(id + 1)];
            let mut data = [0; 1024];
            for dst in data.chunks_exact_mut(128) {
                input = BlockCodec::decode(input, dst);
            }
            assert!(input.is_empty());
            data
        }
    }
}

fn verified_backup(source: &[u8]) -> Vec<u8> {
    let mut writer = backup::Writer::new(source.len() / 1024);
    for file in source.chunks_exact(1024) {
        writer.add(file);
    }
    let bytes = writer.finish();
    let reader = backup::Reader::open(&bytes);
    for i in (0..reader.count()).rev() {
        assert_eq!(&reader.restore(i)[..], &source[i * 1024..(i + 1) * 1024]);
    }
    bytes
}

fn compression(d: &Data) -> Vec<u8> {
    verified_backup(&d.raw)
}
