const fs = require('node:fs');
const path = require('node:path');
const { execFileSync } = require('node:child_process');
const sharp = require('sharp');
const { atlas, cells, width, height, validate } = require('./validate.cjs');

const root = path.resolve(__dirname, '..');
const build = path.join(root, 'build');
const frames = path.join(build, 'frames');
const raw = { width: 360, height: 360, channels: 4 };

function render() {
  fs.mkdirSync(frames, { recursive: true });
  const clt = '/Library/Developer/CommandLineTools';
  const useClt = process.platform === 'darwin' && !process.env.CXX &&
    fs.existsSync(clt + '/usr/bin/clang++') && fs.existsSync(clt + '/SDKs/MacOSX.sdk');
  const compiler = useClt ? clt + '/usr/bin/clang++' : process.env.CXX || 'c++';
  const flags = useClt ? ['-isysroot', clt + '/SDKs/MacOSX.sdk'] : [];
  const executable = path.join(build, 'render');
  execFileSync(compiler, [...flags, '-std=c++17', '-O3', '-ffast-math', '-fno-math-errno',
    '-pthread', path.join(root, 'src/milkfrog.cpp'), '-o', executable], { stdio: 'inherit' });
  execFileSync(executable, [], { cwd: build, stdio: 'inherit' });
}

async function makePreview(images) {
  const sequence = [];
  for (let i = 0; i < 16; i++) {
    const poses = [[7, i%4], [0, i%4], [3, i%4], [1, i%4], [9 + Math.floor(i/8), i%8]];
    const layers = poses.map(([r, c], index) => ({
      input: images.get(`${r}-${c}`), left: width * index, top: 0
    }));
    const create = { width: 5 * width, height, channels: 4, background: '#fff3e8' };
    sequence.push(await sharp({ create }).composite(layers).raw().toBuffer());
  }
  const strip = { width: 5 * width, height: 16 * height, channels: 4, pageHeight: height };
  return sharp(Buffer.concat(sequence), { raw: strip })
    .gif({ delay: 200, loop: 0, effort: 6, dither: 0.4 }).toBuffer();
}

async function buildPet() {
  console.log('Rendering milkfrog…');
  render();
  const images = new Map(), layers = [];
  for (const { row, col, used, left, top } of cells()) {
    if (!used) continue;
    const key = `${row}-${col}`;
    const rgba = fs.readFileSync(path.join(frames, key + '.rgba'));
    const padded = await sharp(rgba, { raw }).resize(196, 196)
      .extend({ top: 7, bottom: 5, left: 0, right: 0, background: '#00000000' }).png().toBuffer();
    const input = await sharp(padded).extract({ left: 2, top: 0, width, height }).png().toBuffer();
    layers.push({ input, top, left });
    images.set(key, input);
  }

  const pixels = await sharp({ create: { ...atlas, background: '#00000000' } })
    .composite(layers).raw().toBuffer();
  // Codex requires all four channels of transparent pixels to be zero.
  for (let i = 0; i < pixels.length; i += 4) {
    if (pixels[i + 3] === 0) pixels.writeUInt32LE(0, i);
  }
  const sheet = await sharp(pixels, { raw: atlas })
    .webp({ lossless: true, exact: true, quality: 80, effort: 5 }).toBuffer();
  const gif = await makePreview(images);
  await validate(sheet, gif, pixels);
  fs.mkdirSync(path.join(root, 'preview'), { recursive: true });
  fs.writeFileSync(path.join(root, 'milkfrog/spritesheet.webp'), sheet);
  fs.writeFileSync(path.join(root, 'preview/milkfrog.gif'), gif);
}

buildPet().catch(error => { console.error(error); process.exitCode = 1; });
