// Optional artwork build: npm install --no-save --no-package-lock @resvg/resvg-js@2.6.2
// Run with node tools/render_icons.cjs. The game builds from the checked-in files.
const fs = require('node:fs');
const path = require('node:path');
const { Resvg } = require('@resvg/resvg-js');

const sizes = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256];
for (const name of ['tee3d', 'tee3d-server']) {
    const base = path.join(__dirname, '..', 'icons', name);
    const svg = fs.readFileSync(base + '.svg');
    // ICONDIR, then one ICONDIRENTRY per PNG. Zero represents 256 pixels.
    const header = Buffer.alloc(6 + 16 * sizes.length);
    header.writeUInt16LE(1, 2);
    header.writeUInt16LE(sizes.length, 4);
    let offset = header.length;
    const images = sizes.map((size, index) => {
        const png = new Resvg(svg, { fitTo: { mode: 'width', value: size } }).render().asPng();
        const entry = 6 + index * 16;
        header[entry] = header[entry + 1] = size % 256;
        header.writeUInt16LE(1, entry + 4);
        header.writeUInt16LE(32, entry + 6);
        header.writeUInt32LE(png.length, entry + 8);
        header.writeUInt32LE(offset, entry + 12);
        offset += png.length;
        return png;
    });
    fs.writeFileSync(base + '.ico', Buffer.concat([header, ...images]));
    fs.writeFileSync(base + '.png', images.at(-1));
}
