"use strict";
// Xbox media descriptor and directory layout from the ports' tools/verify_disc.py.
async function extract(iso, entry) {
  const sector = 2048;
  const decoder = new TextDecoder("latin1");
  async function read(start, size) {
    if (start + size > iso.size) throw Error("Incomplete image. Download the full ISO first.");
    const bytes = await iso.slice(start, start + size).arrayBuffer();
    if (bytes.byteLength !== size) throw Error("Short read. Try a local copy of the ISO.");
    return new DataView(bytes);
  }
  async function find(base, dir, component) {
    if (!dir.directory || !dir.size || dir.size > 32 * 1024 * 1024) throw Error("Invalid disc directory.");
    const table = await read(dir.start, dir.size);
    const pending = [0], seen = new Set();
    while (pending.length) {
      const p = pending.pop();
      if (seen.has(p) || p + 14 > dir.size) continue;
      if (seen.size >= 65536) throw Error("Invalid directory structure.");
      seen.add(p);
      const left = table.getUint16(p, true), right = table.getUint16(p + 2, true);
      if (left === 65535) {
        if (p % sector) pending.push(Math.ceil(p / sector) * sector);
        continue;
      }
      if (left) pending.push(left * 4);
      if (right) pending.push(right * 4);
      const n = table.getUint8(p + 13);
      if (!n || p + 14 + n > dir.size) continue;
      const name = decoder.decode(new Uint8Array(table.buffer, p + 14, n));
      if (name.toLowerCase() === component.toLowerCase()) {
        return {directory: Boolean(table.getUint8(p + 12) & 16),
          start:base + sector * table.getUint32(p + 4, true), size:table.getUint32(p + 8, true)};
      }
    }
    throw Error("Missing " + entry.path + ". Check your game and disc number.");
  }
  for (const base of [0, 0xfb20, 0x20600, 0x2080000, 0xfd90000]) {
    const pos = base + 32 * sector;
    if (pos + 28 > iso.size) continue;
    const header = await read(pos, 28);
    if (decoder.decode(new Uint8Array(header.buffer,0,20)) !== "MICROSOFT*XBOX*MEDIA") continue;
    let dir = {directory:true, start:base + sector * header.getUint32(20,true), size:header.getUint32(24,true)};
    for (const part of entry.path.split("/")) dir = await find(base,dir,part);
    if (dir.directory || !dir.size || dir.size > 256 * 1024 * 1024) throw Error("Unexpected executable size.");
    const bytes = await read(dir.start,dir.size);
    const digest = new Uint8Array(await crypto.subtle.digest("SHA-256",bytes));
    if (Array.from(digest,b=>b.toString(16).padStart(2,"0")).join("") !== entry.sha256)
      throw Error("Different game revision. Check the media ID listed above.");
    return new File([bytes],entry.path.split("/").pop(),{type:"application/octet-stream"});
  }
  throw Error("Choose a full, unpacked Xbox 360 ISO.");
}
if (typeof module !== "undefined") module.exports = extract;
