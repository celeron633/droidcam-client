// Optional: node icon.cjs with sharp installed. ICO contains independent PNG frames.
const sharp = require('sharp');
const fs = require('fs');
async function build() {
    process.chdir(require('path').join(__dirname, '..', 'res'));
    await sharp('theme.svg').resize(96).png().toFile('theme.png');
    const sizes = [16,20,24,32,40,48,64,96,128,256];
    const header = Buffer.alloc(6+16*sizes.length);
    header.writeUInt16LE(1,2);
    header.writeUInt16LE(sizes.length,4);
    const parts = [header];
    let offset = header.length;
    for (const [i,size] of sizes.entries()) {
        const image = await sharp('CamView.svg').resize(size).png().toBuffer();
        const pos = 6+i*16;
        header[pos] = header[pos+1] = size%256;
        header.writeUInt16LE(1,pos+4);
        header.writeUInt16LE(32,pos+6);
        header.writeUInt32LE(image.length,pos+8);
        header.writeUInt32LE(offset,pos+12);
        parts.push(image);
        offset += image.length;
    }
    fs.writeFileSync('CamView.ico',Buffer.concat(parts));
}
build();
