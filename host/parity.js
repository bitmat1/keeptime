// SPDX-License-Identifier: MPL-2.0
// The browser's rules with the same players as parity.c.
const C = require('../web/core.js'); let R = 0;
const rnd = n => { R = (Math.imul(R, 1103515245) + 12345) >>> 0; return (R >>> 16) % n; };
for (let seed = 1; seed <= 40; seed++) {
  R = seed * 7919 >>> 0; const g = C.newGame(null, seed % 3);
  for (let w = 0; g.phase === 'build' && w < 24; w++) {
    for (let i = 0; i < 90; i++) {
      const s = rnd(59), ty = rnd(8), a = rnd(4), b = rnd(4), t = C.at(g, s);
      if (t) { if (a === 0 && g.coins > 140) C.upgrade(g, t); }
      else if (g.coins > 60 + C.TYPES[ty].price) { const q = C.place(g, s, ty); if (a === 1) { C.setLen(q, 16); C.every(q, 1 + b, b); } if (a === 2) C.setLen(q, 8); if (b === 1) C.setSpeed(g, q, 0); if (b === 2) C.buyFast(g, q); if (b === 3) { q.hits[0] = 4; q.hits[2] = 2; } if (ty === 7 && a === 3) q.off = true; }
    }
    C.startWave(g); g.coins += 900; let n = 0;
    while (g.phase === 'wave' && n++ < 9000) { C.advance(g, g.step + 0.5); if (n % 2 === 0) { const s = rnd(59), i = rnd(2), t = C.at(g, s); if (t) { C.manual(g, t, g.step, i); C.answer(g, t, g.step, rnd(9) > 0); g.out = []; } } }
    console.log(seed, w, ['build', 'wave', 'over', 'win'].indexOf(g.phase), g.coins, g.hearts, g.kills);
  }
}
