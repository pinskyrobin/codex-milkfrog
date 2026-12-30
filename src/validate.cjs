const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const sharp = require('sharp');

const root = path.resolve(__dirname, '..');
const width = 192, height = 208;
const atlas = { width: 8 * width, height: 17 * height, channels: 4 };

function* cells() {
  for (let row = 0; row < 17; row++) {
    for (let col = 0; col < 8; col++) {
      const used = col < 4 || row === 9 || row === 10 || (row === 0 && col === 6);
      yield { row, col, used, left: col * width, top: row * height };
    }
  }
}

async function validate(sheet, gif, expectedPixels) {
  const pet = JSON.parse(fs.readFileSync(path.join(root, 'milkfrog/pet.json'), 'utf8'));
  assert.equal(pet.id, 'milkfrog');
  assert.ok(pet.displayName.trim());
  assert.equal(pet.spriteVersionNumber, 3);
  assert.equal(pet.spritesheetPath, 'spritesheet.webp');
  assert.equal(sheet.toString('ascii', 12, 16), 'VP8L', 'Expected a static lossless WebP');
  const { data, info } = await sharp(sheet).raw().toBuffer({ resolveWithObject: true });
  for (const key of Object.keys(atlas)) assert.equal(info[key], atlas[key], key);
  if (expectedPixels) assert(data.equals(expectedPixels), 'WebP encoding changed RGBA values');

  let count = 0;
  for (const { row, col, top, left, used } of cells()) {
    let visible = 0, margin = Infinity;
    for (let y = 0; y < height; y++) {
      for (let x = 0; x < width; x++) {
        const i = 4 * ((top + y) * atlas.width + left + x);
        const alpha = data[i + 3];
        if (alpha) visible++;
        else if (data[i] || data[i+1] || data[i+2]) {
          throw new Error(`Nonzero RGB under transparent pixel in cell (${row}, ${col})`);
        }
        if (alpha > 15) margin = Math.min(margin, x, width-1-x, y, height-1-y);
      }
    }
    const label = `cell (${row}, ${col})`;
    assert(used ? visible > 7000 : visible === 0, `Unexpected pixel count in ${label}: ${visible}`);
    assert(margin >= 2, `Possible clipping in ${label}`);
    if (used) count++;
  }
  assert.equal(count, 77);
  const preview = await sharp(gif, { animated: true }).metadata();
  assert.equal(preview.format, 'gif');
  assert.equal(preview.pages, 16);
  assert.equal(preview.width, 5 * width);
  assert.equal(preview.pageHeight, height);
  console.log('milkfrog · V3 · 1536 × 3536 · 77 frames · 16-frame preview OK');
}

module.exports = { atlas, cells, width, height, validate };
if (require.main === module) {
  validate(fs.readFileSync(path.join(root, 'milkfrog/spritesheet.webp')),
           fs.readFileSync(path.join(root, 'preview/milkfrog.gif')))
    .catch(error => { console.error(error); process.exitCode = 1; });
}
