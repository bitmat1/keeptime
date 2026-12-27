// Keep Time - game rules. SPDX-License-Identifier: MPL-2.0
// Pure logic: no drawing, no sound, no clock. Time is measured in sixteenth-note steps. app/game.c has the same rules
// for the FM-1; host/parity.sh checks that the two play alike.
'use strict';
const Core = (() => {
  const PATH = [];
  for (let x = 0; x < 12; x++) PATH.push([x, 1]);
  PATH.push([11, 2]);
  for (let x = 11; x > 0; x--) PATH.push([x, 3]);
  PATH.push([1, 4]);
  for (let x = 1; x < 12; x++) PATH.push([x, 5]);
  PATH.push([11, 6]);
  for (let x = 11; x > 0; x--) PATH.push([x, 7]);
  const LEN = PATH.length; // 48 squares = 3 bars
  // Every square off the path takes a tower, in reading order: row by row, left to right. It fires at the path square
  // straight below it, else straight above, else the closest
  const SLOTS = [];
  {
    const on = (x, y) => PATH.findIndex(p => p[0] === x && p[1] === y);
    for (let y = 0; y < 9; y++) for (let x = 0; x < 12; x++) {
      if (on(x, y) >= 0 || (x === 0 && y === 7)) continue;
      let p = on(x, y + 1); if (p < 0) p = on(x, y - 1);
      if (p < 0) { let best = 1e9; PATH.forEach(([a, b], i) => { const d = (a - x) ** 2 + (b - y) ** 2; if (d <= best) { best = d; p = i; } }); }
      SLOTS.push({ x, y, p });
    }
  }
  // Tower jobs. Names and looks come from the theme.
  const TYPES = [
    { job: 'Cheap filler', price: 50, dmg: 7, engine: 5, preset: 0, note: 72, pat: [1,1,1,1] },
    { job: 'All-rounder', price: 70, dmg: 10, engine: 0, preset: 0, note: 48, pat: [1,1,1,1] },
    { job: 'Breaks armour', price: 90, dmg: 14, engine: 7, preset: 2, note: 60, pat: [0,1,0,1] },
    { job: 'Double vs swarms', price: 100, dmg: 11, engine: 3, preset: 0, note: 60, pat: [1,0,1,1] },
    { job: 'Heavy hitter', price: 120, dmg: 18, engine: 1, preset: 0, note: 36, pat: [1,0,1,0] },
    { job: 'Boosts neighbours', price: 150, dmg: 18, engine: 4, preset: 0, note: 60, pat: [1,0,0,0] },
    { job: 'Weakens targets', price: 170, dmg: 14, engine: 6, preset: 0, note: 60, pat: [1,0,1,0] },
    { job: 'Ignores shields', price: 200, dmg: 30, engine: 2, preset: 0, note: 72, pat: [0,0,1,0] },
  ];
  // gaps: squares between one monster and the next, repeating: the wave's rhythm
  const WAVES = [
    { n: 32, gaps: [4], hp: 18, trick: '' },
    { n: 32, gaps: [4], hp: 26, trick: 'dodge', tip: 'Half-dodges the first shot' },
    { n: 32, gaps: [4], hp: 46, trick: 'share', tip: 'Shares damage with the one behind' },
    { n: 48, gaps: [4, 2, 2], hp: 62, trick: '', tip: 'They gallop' },
    { n: 20, gaps: [8], hp: 44, trick: 'armour', tip: 'Armoured' },
    { n: 64, gaps: [2], hp: 100, trick: 'swarm', tip: 'A swarm' },
    { n: 42, gaps: [3, 3, 2], hp: 110, trick: 'heal', tip: 'Heals every bar' },
    { n: 32, gaps: [6, 2], hp: 105, trick: 'shield', tip: 'Shielded' },
    { n: 30, gaps: [3, 3, 4, 2, 4], hp: 105, trick: 'armour shield', tip: 'Armoured and shielded' },
    { n: 44, gaps: [4], hp: 85, trick: 'mute', tip: 'Silences towers', boss: 8 },
  ];
  // The rhythms of the waves after the tenth
  const RHYTHMS = [[4], [2, 2, 4], [3, 3, 2], [6, 2], [3, 3, 4, 2, 4], [2], [4, 4, 2, 2, 4], [5, 3], [2, 4, 2], [3, 2, 3], [4, 3, 3, 3, 3], [8, 2, 2, 4]];
  const TOUGH = [100, 100, 90, 100, 92, 110, 88, 88, 82, 72]; // health against the curve, %, by monster: its trick counts too
  const DIFFS = [{ n: 'Normal', hp: 160, coins: 320, solo: 5 }, { n: 'Easy', hp: 100, coins: 320, solo: 4 }, { n: 'Hard', hp: 210, coins: 320, solo: 6 }];
  const LENGTHS = [4, 8, 16, 32];
  const SPEEDS = ['1/2', '1x', '2x']; // sequencer steps against passing monsters: a tower's `speed` is 0, 1 or 2
  const HEARTS = 10, MAXLV = 3, FILL = 4; // FILL: empty places between the last wave's crowd and its boss
  const div = (a, b) => Math.floor(a / b);

  // A wave won whole pays for about two towers: 236 coins at first, 400 (two of the dearest) in the end. Two thirds of
  // it comes with the kills
  // Wave w (0 = the first), at a difficulty. After the tenth the ten monsters come round again, ever harder
  function wave(w, diff = 0) {
    const i = w % 10, b = WAVES[i], c = div(w, 10), tough = 100 + div((DIFFS[diff].hp - 100) * Math.min(w, 5), 5); // the difficulty comes in over the first six waves
    const purse = n => { const I = Math.min(400, 236 + 6 * w), kills = n - (b.boss ? FILL : 0), pay = div(I * 13 + kills * 10, kills * 20); return { pay, bonus: I - pay * kills }; };
    if (!c) return { ...b, ...purse(b.n), type: i, hp: Math.max(1, div(b.hp * tough, 100)), shields: 2 };
    const a = w - 9, h = Math.min(a, 1000), L = div((260 + 52 * h) * (128 + 3 * h), 200), gaps = b.boss ? b.gaps : RHYTHMS[(i * 5 + c * 3 + 1) % 12];
    const tot = gaps.reduce((x, y) => x + y, 0), n = b.boss ? b.n : Math.min(60, div(128 * gaps.length, tot));
    return { ...b, type: i, gaps, n, hp: Math.max(1, div(div(L * TOUGH[i], 100) * tough, 100)), ...purse(n), shields: 2 + c };
  }
  function lay(s, gaps) { s.gaps = gaps; s.pre = [0]; for (const g of gaps) s.pre.push(s.pre[s.pre.length - 1] + g); s.tot = s.pre.pop(); return s; }
  const spawn = (s, k) => div(k, s.gaps.length) * s.tot + s.pre[k % s.gaps.length];
  const firstAt = (s, d) => { let k = d > 0 ? div(d, s.tot) * s.gaps.length : 0; while (spawn(s, k) < d) k++; return k; }; // the first marcher d steps in, or later

  function newGame(seed, diff = 0) {
    const G = { coins: DIFFS[diff].coins, hearts: HEARTS, wave: 0, diff, jam: false, phase: 'build', towers: [], streams: [], step: 0, id: 1, rng: 1,
      solo: { state: 0, len: 0, at: 0, notes: [] }, kills: 0, shots: 0, spent: 0, out: [] };
    if (seed) for (const s of seed) { const t = place(G, s.slot, s.type, s.note, true); if (t) Object.assign(t, s.set || {}); }
    ghosts(G, 0);
    return G;
  }
  // Each tower has one engine of its own, so an engine names its tower (songs saved before 0.7 mixed them)
  const typeOf = engine => TYPES.findIndex(q => q.engine === engine);
  const at = (G, slot) => G.towers.find(t => t.slot === slot);
  const slotAt = (x, y) => SLOTS.findIndex(s => s.x === x && s.y === y);
  function ghosts(G, start) { G.streams.push(lay({ start, count: Infinity, ghost: true, next: {}, arrive: 0 }, wave(G.wave).gaps)); }
  // The ghosts already marching take the coming wave's rhythm (a loaded game)
  function relay(G) { for (const s of G.streams) if (s.count === Infinity) { lay(s, wave(G.wave).gaps); s.next = {}; } }
  function pay(G, price) { if (G.jam) return true; if (G.coins < price) return false; G.coins -= price; G.spent += price; return true; } // a jam is free
  function place(G, slot, type, note, free) {
    const T = TYPES[type];
    if (at(G, slot) || G.phase !== 'build' || (!free && !pay(G, T.price))) return null;
    const n = note == null ? T.note : note;
    const t = { id: G.id++, slot, type, note: n, level: 1, engine: T.engine, preset: T.preset, pat: T.pat.map(v => v ? n : null), hits: T.pat.map(() => 1),
      arp: 0, speed: 1, fast: false, off: false, mute: 0, quiet: -1, lastManual: -9, tone: 60, decay: 50, level_: 75, pan: 50, attack: 0, sustain: 0, punch: 50, drive: 0,
      rate: 30, vib: 0, wob: 0, echo: 10, verb: 15, crush: 0 };
    G.towers.push(t);
    return t;
  }
  const upCost = t => TYPES[t.type].price;
  function upgrade(G, t) {
    if (G.phase !== 'build' || t.level >= MAXLV || !pay(G, upCost(t))) return false;
    t.level++; return true;
  }
  const sellValue = t => div(TYPES[t.type].price * (t.level + (t.fast ? 1 : 0)) * 7, 10);
  function sell(G, t) {
    if (G.phase !== 'build') return false;
    if (!G.jam) G.coins += sellValue(t);
    G.towers.splice(G.towers.indexOf(t), 1); return true;
  }
  function move(G, t, slot) { if (G.phase !== 'build' || at(G, slot)) return false; t.slot = slot; for (const s of G.streams) delete s.next[t.id]; return true; }
  function setLen(t, len) { const p = t.pat, h = t.hits; t.pat = Array.from({ length: len }, (_, i) => p[i % p.length]); t.hits = Array.from({ length: len }, (_, i) => h[i % h.length]); }
  // "Every N": fire at one monster in N, starting from monster `off`
  function every(t, n, off) { t.pat = t.pat.map((_, i) => i % n === off % n ? t.note : null); }
  // Sequencer step j of a line of marchers: when it comes (steps after the first marcher), and how many a line of n holds
  const seqTime = (s, t, j) => t.speed === 0 ? spawn(s, j * 2) : t.speed === 1 ? spawn(s, j) : j % 2 ? (spawn(s, div(j, 2)) + spawn(s, div(j, 2) + 1)) / 2 : spawn(s, j / 2);
  const seqN = (n, t) => n === Infinity ? n : Math.ceil(n * 2 ** t.speed / 2);
  // The step a tower has reached at `d` steps after the first marcher passed it (-1: none yet)
  function seqAt(s, t, d) { if (d < 0) return -1; let j = Math.max(0, div(firstAt(s, d) * 2 ** t.speed, 2) - 2); while (seqTime(s, t, j + 1) <= d) j++; return j; }
  // A step's hits come quickly: half a sixteenth apart, or closer when the next step is near
  const hitGap = (s, t, j, h) => Math.min(0.5, Math.floor((seqTime(s, t, j + 1) - seqTime(s, t, j)) * 256 / h) / 256);
  function setSpeed(G, t, sp) { if (sp === 2 && !t.fast) return false; t.speed = sp; for (const s of G.streams) delete s.next[t.id]; return true; }
  // Double speed is an upgrade, at the tower's price: twice the shots
  const fastCost = t => TYPES[t.type].price;
  function buyFast(G, t) { if (G.phase !== 'build' || t.fast || !pay(G, fastCost(t))) return false; t.fast = true; return setSpeed(G, t, 2); }
  // Resting charges a tower: each monster let by adds half a shot, up to six. Counted in monsters, not steps, so the
  // same rhythm hits alike at any speed
  function charge(t, k) { let r = 1; const L = t.pat.length; while (r < 14 && r < L && t.pat[(((k - r) % L) + L) % L] == null) r++; return Math.min(4, Math.max(1, 0.5 + r * 0.5 * 2 / 2 ** t.speed)); }
  const damage = (G, t, k) => {
    let d = TYPES[t.type].dmg * t.level * (k == null ? 1 : charge(t, k));
    const a = SLOTS[t.slot];
    for (const o of G.towers) if (o.type === 5 && o !== t && !o.mute && !o.off) { const b = SLOTS[o.slot]; if (Math.max(Math.abs(a.x - b.x), Math.abs(a.y - b.y)) <= 2) { d *= 1.25; break; } }
    return d;
  };
  function startWave(G) {
    if (G.phase !== 'build' || G.jam) return false;
    const w = wave(G.wave, G.diff), old = G.streams[G.streams.length - 1];
    const st = Math.max(Math.ceil((G.step + 1) / 16) * 16, old.start);
    old.count = firstAt(old, st - old.start);
    const has = x => w.trick.includes(x);
    const m = Array.from({ length: w.n }, (_, k) => {
      const seg = !!w.boss && k >= w.n - w.boss, gone = !!w.boss && !seg && k >= w.n - w.boss - FILL;
      const hp = div(w.hp * (seg ? 5 : 4) + 2, 4);
      return { k, hp, max: hp, alive: !gone, armour: has('armour'), shield: has('shield') ? w.shields : 0, dodge: has('dodge'), fog: false,
        mute: has('mute') && !seg && k % 4 === 0, seg, die: -1e9, hit: -9 };
    });
    const s = lay({ start: st, count: w.n, m, wave: G.wave, type: w.type, pay: w.pay, trick: w.trick, next: {}, arrive: 0, heal: 0, head: w.boss ? w.n - w.boss : -1, solo: w.boss ? 0 : -1 }, w.gaps);
    G.streams.push(s);
    ghosts(G, Math.ceil((st + spawn(s, w.n)) / 16) * 16);
    G.phase = 'wave';
    return st;
  }
  const fighting = G => G.streams.find(s => s.m && !s.done);
  const posOf = (s, k, step) => step - s.start - spawn(s, k);

  // Nearest living monsters to a path square, closest first
  function near(s, p, step, reach) {
    const r = [];
    for (const m of s.m) if (m.alive) { const q = posOf(s, m.k, step); if (q >= 0 && q < LEN && Math.abs(q - p) <= reach) r.push([Math.abs(q - p), m]); }
    return r.sort((a, b) => a[0] - b[0] || a[1].k - b[1].k).map(x => x[1]);
  }
  function fell(G, s, m, step) { m.alive = false; m.die = step; G.kills++; G.coins += s.pay; G.out.push({ e: 'kill', step, m, s }); }
  function hurt(G, s, t, m, d, step) {
    if (m.dodge) { m.dodge = false; d *= 0.4; G.out.push({ e: 'miss', step, m, s }); }
    if (m.shield > 0 && t.type !== 7) { m.shield--; m.hit = step; G.out.push({ e: 'clink', step, m, s }); return 0; }
    if (m.armour) { if (t.type === 2) m.armour = false; else d *= 0.6; }
    if (t.type === 3 && s.trick === 'swarm') d *= 2;
    if (m.fog) d *= 1.2;
    if (t.type === 6) m.fog = true;
    if (s.trick === 'share') { const b = s.m[m.k + 1]; if (b && b.alive && b.hp > d / 2) { b.hp -= d * 0.3; d *= 0.7; } }
    const left = Math.max(0, d - m.hp);
    m.hp -= d; m.hit = step;
    if (m.hp <= 0.01) fell(G, s, m, step);
    else if (m.mute && !t.mute) { m.mute = false; t.mute = 2; G.out.push({ e: 'mute', step, t, m, s }); }
    return left;
  }
  function strike(G, t, s, targets, d, step) {
    let left = d;
    for (let i = 0; i < targets.length && i < 3 && left > 0.5; i++) left = hurt(G, s, t, targets[i], left, step);
  }
  // The note actually heard, after the arpeggio setting
  function noteFor(t, k) { const n = t.pat[k % t.pat.length]; return n == null ? null : [n, k % 2 ? n + 12 : n, null][t.arp === 2 ? 2 : t.arp] ?? { chord: n, i: k % 4 }; }
  // Sequencer step k's hit number `sub`: a step's hits share its damage, so rolls are for the ear. Shots cost nothing
  function fire(G, t, s, k, step, sub) {
    if (t.off || t.pat[k % t.pat.length] == null || t.quiet > step) return;
    const note = noteFor(t, k), p = SLOTS[t.slot].p, mk = Math.floor(k * 2 / 2 ** t.speed); // the marcher passing
    if (t.mute) { G.out.push({ e: 'muted', step, t }); return; }
    const targets = s.ghost ? [] : near(s, p, step, 4.1);
    if (!targets.length) { G.out.push({ e: 'shot', step, t, note, sub, ghost: true, s, k: mk }); return; } // free: only ghosts here
    G.shots++;
    G.out.push({ e: 'shot', step, t, note, sub, s, k: targets[0].k });
    strike(G, t, s, targets, damage(G, t, k) / t.hits[k % t.pat.length], step);
  }
  // Playing a tower by hand: free, weaker, up to one hit per sixteenth, doubled in time with the beat
  function manual(G, t, step, inTime) {
    t.quiet = step + 4;
    if (t.mute) { t.mute--; G.out.push({ e: t.mute ? 'waking' : 'wake', step, t }); return { woke: !t.mute }; }
    const s = fighting(G);
    if (!s || step - t.lastManual < 0.9) return null;
    const targets = near(s, SLOTS[t.slot].p, step, 2.6);
    if (!targets.length) return null;
    t.lastManual = step;
    G.out.push({ e: 'manual', step, t, s, k: targets[0].k, inTime });
    strike(G, t, s, targets.slice(0, 1), damage(G, t) * (inTime ? 0.5 : 0.25), step);
    settle(G, step);
    return { inTime };
  }

  // Boss solos: twice the boss plays a phrase, two steps a note, then waits. Playing it back in order on a tower
  // within ten squares of the boss takes half of every segment's health.
  const SOLO_GAP = 40, SOLO_WAIT = 39, SOLO_REACH = 10;
  const rnd = (G, n) => { G.rng = (Math.imul(G.rng, 1103515245) + 12345) >>> 0; return (G.rng >>> 16) % n; };
  const soloLen = (w, diff) => Math.min(8, DIFFS[diff].solo + div(w, 10));
  const bossLives = s => s.head >= 0 && s.m.slice(s.head).some(m => m.alive);
  function soloTime(G, s, e) {
    const L = soloLen(s.wave, G.diff), r = div(e, L + 2), i = e % (L + 2);
    return r > 1 ? Infinity : s.start + spawn(s, s.head) - 8 + r * SOLO_GAP + (i < L ? i * 2 : i === L ? L * 2 : SOLO_WAIT);
  }
  function soloEvent(G, s, e, step) {
    const L = soloLen(s.wave, G.diff), i = e % (L + 2), o = G.solo;
    if (s.done || !bossLives(s)) { o.state = 0; return; }
    if (i === 0) { o.state = 1; o.len = L; o.at = 0; o.notes = []; for (let k = 0; k < L; k++) { let d = rnd(G, 6); if (k && d === o.notes[k - 1]) d = (d + 1) % 6; o.notes.push(d); } }
    if (o.state === 0) return;
    if (i < L) G.out.push({ e: 'solo', step, s, i, note: o.notes[i] });
    else if (i === L) { o.state = 2; G.out.push({ e: 'sologo', step, s }); }
    else { o.state = 0; G.out.push({ e: 'soloend', step, s }); }
  }
  const inReach = (G, t, step) => { const s = fighting(G); return !!s && s.head >= 0 && s.m.some(m => { const q = posOf(s, m.k, step); return m.seg && m.alive && q >= 0 && q <= LEN && Math.abs(q - SLOTS[t.slot].p) <= SOLO_REACH; }); };
  // A key played on tower t while the boss listens. right: it is the next note. -> 'far' 'wrong' 'right' 'won', or null
  function answer(G, t, step, right) {
    const o = G.solo, s = fighting(G);
    if (o.state !== 2 || !s) return null;
    if (!inReach(G, t, step)) return 'far';
    if (!right) { o.at = 0; return 'wrong'; }
    if (++o.at < o.len) return 'right';
    o.state = 0; G.coins += 40; G.out.push({ e: 'solowin', step, s, t });
    for (const m of s.m) if (m.seg && m.alive) { m.hp -= m.max * 0.5; m.hit = step; if (m.hp <= 0.01) fell(G, s, m, step); }
    settle(G, step);
    return 'won';
  }
  function settle(G, step) {
    const s = fighting(G);
    if (!s || G.phase !== 'wave') return;
    if (G.hearts <= 0) { s.done = true; G.solo.state = 0; G.phase = 'over'; G.out.push({ e: 'over', step }); return; }
    if (s.m.some(m => m.alive)) return;
    s.done = true; G.solo.state = 0;
    G.towers.forEach(t => { t.mute = 0; });
    const bonus = wave(G.wave).bonus;
    G.coins += bonus; G.wave++; G.phase = 'build';
    const g = G.streams[G.streams.length - 1];
    if (g.start > step) lay(g, wave(G.wave).gaps);
    G.out.push({ e: G.wave % 10 ? 'clear' : 'win', step, bonus });
  }
  // Resolve everything that happens up to step `to`
  function advance(G, to) {
    const from = G.step, ev = [];
    for (const s of G.streams) {
      for (const t of G.towers) {
        const base = s.start + SLOTS[t.slot].p, n = seqN(s.count, t);
        let q = s.next[t.id];
        if (!q) { let j = from >= base ? Math.max(0, seqAt(s, t, from - base)) : 0; while (j < n && base + seqTime(s, t, j) <= from) j++; q = [j, 0]; }
        for (;;) {
          if (q[0] >= n) break;
          const i = q[0] % t.pat.length, h = t.pat[i] == null ? 1 : t.hits[i], e = base + seqTime(s, t, q[0]) + (q[1] ? q[1] * hitGap(s, t, q[0], h) : 0);
          if (e > to) break;
          ev.push([e, t, s, q[0], q[1]]);
          q = q[1] + 1 < h ? [q[0], q[1] + 1] : [q[0] + 1, 0];
        }
        s.next[t.id] = q;
      }
      if (s.m) for (; s.arrive < s.count && s.start + spawn(s, s.arrive) + LEN <= to; s.arrive++) ev.push([s.start + spawn(s, s.arrive) + LEN, null, s, s.arrive]);
      if (s.solo >= 0) for (let e; (e = soloTime(G, s, s.solo)) <= to; s.solo++) ev.push([e, 'solo', s, s.solo]);
      if (s.trick === 'heal' && !s.done) { const b = Math.floor((to - s.start) / 16); if (b > s.heal) { s.heal = b; for (const m of s.m) if (m.alive) m.hp = Math.min(m.max, m.hp + m.max * 0.06); } }
    }
    const rank = t => t === 'solo' ? 999 : t ? t.slot : 99;
    ev.sort((a, b) => a[0] - b[0] || rank(a[1]) - rank(b[1])); // ties: path order, arrivals, the boss's solo
    for (const [step, t, s, k, sub] of ev) {
      if (t === 'solo') { soloEvent(G, s, k, step); continue; }
      if (t) fire(G, t, s, k, step, sub);
      else if (s.m[k].alive && !s.done) { s.m[k].alive = false; s.m[k].in = true; s.m[k].die = step; G.hearts--; G.out.push({ e: 'leak', step, s, m: s.m[k] }); }
      settle(G, step);
    }
    G.step = to;
    G.streams = G.streams.filter(s => s.count === Infinity || s.start + spawn(s, s.count) + LEN + 2 > to);
    const o = G.out; G.out = [];
    return o;
  }
  return { typeOf, relay, DIFFS, SPEEDS, wave, seqTime, seqN, seqAt, setSpeed, fastCost, buyFast, answer, inReach, slotAt, PATH, LEN, SLOTS, TYPES, LENGTHS, HEARTS, MAXLV, newGame, at, place, upgrade, upCost, sell, sellValue, move, setLen, every, charge, damage, startWave, fighting, posOf, manual, advance, spawn, firstAt };
})();
if (typeof module !== 'undefined') module.exports = Core;
