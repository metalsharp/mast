// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
// Node's worker_threads: four workers find primes, hash and sort, and post back; the main thread checks.
const { Worker, isMainThread, parentPort, workerData } = require('worker_threads');
const crypto = require('crypto');
function primes(from, to) {
  let n = 0;
  for (let i = Math.max(2, from); i < to; i++) {
    let p = true;
    for (let d = 2; d * d <= i; d++) if (i % d === 0) { p = false; break; }
    if (p) n++;
  }
  return n;
}
if (isMainThread) {
  const parts = 4, top = 400000;
  let done = 0, total = 0;
  const hashes = [];
  const t0 = Date.now();
  for (let i = 0; i < parts; i++) {
    const w = new Worker(__filename, { workerData: { from: (top / parts) * i, to: (top / parts) * (i + 1), i } });
    w.on('message', (m) => {
      total += m.primes;
      hashes[m.i] = m.hash;
      if (++done === parts) {
        const shared = new SharedArrayBuffer(4 * parts);
        console.log('primes', total);
        console.log('hash', crypto.createHash('sha256').update(hashes.join(',')).digest('hex').slice(0, 16));
        console.log('shared', new Int32Array(shared).length);
        console.log('time', ((Date.now() - t0) / 1000).toFixed(2));
      }
    });
    w.on('error', (e) => { console.log('error', e.message); process.exitCode = 1; });
  }
} else {
  const { from, to, i } = workerData;
  const a = [];
  for (let k = 0; k < 50000; k++) a.push((k * 7919 + i) % 100003);
  a.sort((x, y) => x - y);
  const h = crypto.createHash('sha256').update(a.join(':')).digest('hex');
  parentPort.postMessage({ primes: primes(from, to), hash: h, i });
}
