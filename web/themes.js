// Keep Time - the four themes and everything drawn on the map. SPDX-License-Identifier: MPL-2.0
'use strict';
const Art = (() => {
  const TAU = Math.PI * 2;
  // monster recipe: body eyes legs mouth top colour colour2
  const M = (n, r, a, b) => { const [body, eyes, legs, mouth, top] = r.split(' '); return { n, body, eyes, legs, mouth, top, a, b }; };
  const THEMES = [
    { name: 'Medieval', home: 'castle', room: 2.4,
      ground: '#3f6b3a', ground2: '#4b7b43', path: '#c9bda6', edge: '#7d725f', dash: '#a3967f', ink: '#fff6df', panel: '#33241c', line: '#7a5a3c', hot: '#ffce4a', slot: '#2c4f2a', shell: '#5a3524', shell2: '#3d2217',
      towers: ['Ticker', 'Thumper', 'Cracker', 'Plucker', 'Growler', 'Choir', 'Fogger', 'Bell'],
      cols: ['#ffd65c', '#e2574c', '#f08a3c', '#7fc8e8', '#8a5bd1', '#f49ac1', '#9fb7a6', '#f5e6b0'],
      mon: [M('Blinker', 'ball big lash none none', '#f4ead5', '#d86a8a'), M('Kneebler', 'slab two feet grin knee', '#e59a7a', '#a8533f'), M('Toothbag', 'sack none feet teeth none', '#b5793e', '#6d4321'), M('Tonguetwin', 'blob two feet tongue horn', '#9ecb5a', '#e0486a'), M('Gramosnail', 'shell stalk slime none horn3', '#c98b4a', '#f0c55a'), M('Fingerling', 'hand many feet none none', '#e8d3b4', '#7d4d9b'), M('Aspicube', 'cube fish none grin none', '#7fd4b0', '#2f7f6b'), M('Umbrellope', 'blob two feet beak brella', '#c9a26b', '#d2453d'), M('Grandfather Tick', 'ball three six fang clock', '#8b3a3a', '#e8c25a'), M('Muffler', 'muff none wing none none', '#8f86a8', '#5c5376')], boss: 'The Great Hush' },
    { name: 'Sci-fi', home: 'reactor', room: 1.2,
      ground: '#1b1740', ground2: '#241f55', path: '#4a5a8c', edge: '#8fa6e8', dash: '#7f93cf', ink: '#eef4ff', panel: '#141034', line: '#5a56b0', hot: '#5df2d6', slot: '#2f2a6b', shell: '#d5d9e6', shell2: '#9aa1b8',
      towers: ['Pinger', 'Thud Cannon', 'Shatter Ray', 'Arc Harp', 'Sub Driver', 'Choir Array', 'Static Mist', 'Chime Laser'],
      cols: ['#f9f871', '#ff5d73', '#ff9d4d', '#4dd8ff', '#a06bff', '#ff8ad6', '#9fd6c8', '#ffffff'],
      mon: [M('Blip Eye', 'ball big hover none ant', '#d9f2ff', '#3aa0ff'), M('Kneebot', 'slab two feet grid knee', '#a9b4cf', '#5e6a91'), M('Magnet Maw', 'sack none feet teeth horn', '#e2505e', '#7c1f35'), M('Twin Socket', 'blob two hover tongue ant', '#8fe36a', '#ffb03a'), M('Satellug', 'shell stalk slime none dish', '#8aa0c8', '#f2f5ff'), M('Handroid', 'hand many feet none ant', '#c6cede', '#ff5d73'), M('Gelatron', 'cube fish hover grin none', '#63e6c8', '#1c8f8a'), M('Beam Brolly', 'blob three hover beak brella', '#b48cff', '#5df2d6'), M('Reactor Tick', 'ball three six fang clock', '#ff8a4a', '#fff08a'), M('Null Moth', 'muff none wing none ant', '#6c6f8e', '#3b3d59')], boss: 'The Dead Channel' },
    { name: 'Underwater', home: 'palace', room: 3.2,
      ground: '#0e5a78', ground2: '#12698a', path: '#f0d79a', edge: '#bd9a5b', dash: '#d2b272', ink: '#f2fdff', panel: '#073a52', line: '#3a8ca8', hot: '#ff9d7a', slot: '#0a4660', shell: '#f2b8a0', shell2: '#d98a72',
      towers: ['Bubble Tick', 'Clam Drum', 'Snap Shrimp', 'Reef Harp', 'Whale Pipe', 'Siren Shell', 'Ink Vent', 'Pearl Chime'],
      cols: ['#bff3ff', '#ff7a6b', '#ffb14d', '#ff8fc0', '#7d8bff', '#ffc9dd', '#6f5a9c', '#fffbe8'],
      mon: [M('Peeper Polyp', 'ball big tent none spike', '#ffe1ec', '#ff6fa0'), M('Shrimp Knuckle', 'slab two feet grin ant', '#ff9a7a', '#c9503c'), M('Purse of Teeth', 'sack none tent teeth none', '#6a4b8c', '#3c2757'), M('Kissing Eel', 'blob two tent tongue fin', '#7ccf7a', '#ff6f91'), M('Tuba Whelk', 'shell stalk slime none horn3', '#e0a0b8', '#ffd98a'), M('Glove Crab', 'hand many six none none', '#ff7f5c', '#ffe08a'), M('Jelly Crate', 'cube fish tent grin none', '#9be7ff', '#2f8fb8'), M('Parasol Ray', 'blob two tent beak brella', '#8a9be8', '#ffd05c'), M('Barnacle Clock', 'ball three six fang clock', '#a9a08a', '#ffe9a8'), M('Hush Puffer', 'muff none fins none spike', '#6f8f9f', '#456270')], boss: 'The Deep Quiet' },
    { name: 'Insects', home: 'flower', room: 0.9,
      ground: '#6aa83a', ground2: '#78b646', path: '#9a6a42', edge: '#5e3c22', dash: '#7d5432', ink: '#fffbe9', panel: '#2b2413', line: '#7d7a35', hot: '#ff7aa8', slot: '#47752a', shell: '#8fb04a', shell2: '#6a8733',
      towers: ['Seed Spitter', 'Pumpkin Drum', 'Snapdragon', 'Web Harp', 'Bumble Horn', 'Bluebell Choir', 'Puffball', 'Dewdrop Chime'],
      cols: ['#ffe15a', '#ff8b2e', '#ff5d6c', '#f3f1e6', '#ffc02e', '#7f9bff', '#d8c7a6', '#a8f0ff'],
      mon: [M('Lash Louse', 'ball big six none ant', '#efe6c4', '#7a9e3a'), M('Kneehopper', 'slab two feet grin ant', '#8ccf4a', '#4a7f23'), M('Jawbug', 'sack none six teeth horn', '#a3482f', '#5b2114'), M('Lickerfly', 'blob two wing tongue ant', '#5fa8a0', '#ff6a9a'), M('Horn Weevil', 'shell stalk six none horn3', '#5b6fb0', '#ffcf5a'), M('Glove Mite', 'hand many six none ant', '#e86a9a', '#ffe08a'), M('Jelly Grub', 'cube fish six grin ant', '#f0e29a', '#c08a2f'), M('Parasol Beetle', 'blob two six beak brella', '#6a5a4a', '#e8403a'), M('Pendulum Flea', 'ball three six fang clock', '#7a4a8c', '#ffd76a'), M('Muffle Moth', 'muff none wing none ant', '#b8a48c', '#7a6650')], boss: 'The Silent Queen' },
  ];
  const el = (c, x, y, rx, ry, f, r = 0) => { c.beginPath(); c.ellipse(x, y, rx, ry ?? rx, r, 0, TAU); if (f) { c.fillStyle = f; c.fill(); } };
  const poly = (c, f, ...p) => { c.beginPath(); for (let i = 0; i < p.length; i += 2) c.lineTo(p[i], p[i + 1]); c.closePath(); c.fillStyle = f; c.fill(); };
  const line = (c, col, w, ...p) => { c.beginPath(); c.moveTo(p[0], p[1]); for (let i = 2; i < p.length; i += 2) c.lineTo(p[i], p[i + 1]); c.strokeStyle = col; c.lineWidth = w; c.lineCap = c.lineJoin = 'round'; c.stroke(); };
  const rr = (c, x, y, w, h, r, f) => { c.beginPath(); c.roundRect(x, y, w, h, r); if (f) { c.fillStyle = f; c.fill(); } };
  const eye = (c, x, y, r, look = 0.3) => { el(c, x, y, r, r, '#fff'); el(c, x + r * look, y, r * 0.55, r * 0.55, '#1b1420'); };

  // A monster in a box about 22 wide, feet at y = 10. f = walk cycle 0..1
  function monster(c, m, f, o = {}) {
    const s = Math.sin(f * TAU), dk = m.b, D = '#1b1420';
    c.save();
    if (m.legs === 'hover' || m.legs === 'wing' || m.legs === 'tent' || m.legs === 'fins') c.translate(0, -2 + s * 1.2);
    // back parts
    if (m.legs === 'wing') for (const d of [-1, 1]) { c.save(); c.scale(d, 1); c.rotate(-0.25 + s * 0.35); el(c, 10, -4, 6.5, 4.5, m.b, -0.4); el(c, 9, 2, 4.5, 3, m.b, 0.4); el(c, 10, -4, 2, 1.6, m.a); c.restore(); }
    if (m.legs === 'fins') for (const d of [-1, 1]) poly(c, dk, d * 7, -2, d * 13, -6 + s * 2, d * 12, 3 + s * 2);
    if (m.legs === 'feet') for (const d of [-1, 1]) { const k = s * d * 2.4; line(c, dk, 2.6, d * 3.5, 4, d * 4 + k * 0.4, 9 - Math.max(0, k)); el(c, d * 4 + k * 0.4 + 1, 9.4 - Math.max(0, k), 2.6, 1.5, dk); }
    if (m.legs === 'six') for (const d of [-1, 1]) for (let i = 0; i < 3; i++) { const k = Math.sin(f * TAU + i * 2 + d) * 1.6; line(c, dk, 1.6, d * 5, 1 + i * 2, d * (10 + (i === 1 ? 1.5 : 0)), i * 3 - 1 + k, d * (11 + (i === 1 ? 1.5 : 0)), 6 + i * 1.8 + k); }
    if (m.legs === 'lash') for (let i = -3; i <= 3; i++) line(c, dk, 1.5, i * 2.2, 5, i * 2.9 + Math.sin(f * TAU + i) * 1.1, 10.5 - Math.abs(i) * 0.7);
    if (m.legs === 'tent') for (let i = -2; i <= 2; i++) { const k = Math.sin(f * TAU + i * 1.3) * 1.6; line(c, dk, 2, i * 3, 4, i * 3.3 + k, 8, i * 3 - k, 11.5); }
    if (m.legs === 'hover') { c.globalAlpha *= 0.55; el(c, 0, 11.5, 6 + s, 1.6, m.b); c.globalAlpha /= 0.55; }
    if (m.legs === 'slime') { el(c, 0, 8.6, 11 + s, 2.6, m.b); el(c, 7, 6, 4.5, 4.5, m.b); }
    // head gear behind the body
    if (m.top === 'horn') for (const d of [-1, 1]) poly(c, '#fff3d6', d * 3, -6, d * 9, -12, d * 7, -4);
    if (m.top === 'ant') for (const d of [-1, 1]) { line(c, dk, 1.2, d * 2, -6, d * 5, -11 + s * 0.8); el(c, d * 5, -11.5 + s * 0.8, 1.5, 1.5, m.b); }
    if (m.top === 'spike') for (let i = 0; i < 7; i++) { const a = Math.PI + i * Math.PI / 6; line(c, dk, 1.6, Math.cos(a) * 7, Math.sin(a) * 7 - 1, Math.cos(a) * 11, Math.sin(a) * 11 - 1); }
    if (m.top === 'fin') poly(c, dk, -4, -6, 0, -13, 5, -6);
    if (m.top === 'brella') { line(c, dk, 1.4, 0, 0, 0, -11); c.beginPath(); c.arc(0, -8, 10, Math.PI, 0); for (let i = 0; i < 4; i++) c.quadraticCurveTo(7.5 - i * 5, -10.5, 5 - i * 5, -8); c.fillStyle = m.b; c.fill(); el(c, -3, -13.5, 3, 1.4, '#ffffff55', -0.4); }
    if (m.top === 'horn3') { c.save(); c.translate(-2, -5); c.rotate(-0.5 + s * 0.06); poly(c, m.b, -1, 3, 1, 3, 6.5, -8, -6.5, -8); el(c, 0, -8, 6.5, 2.2, m.b); el(c, 0, -8, 4.6, 1.4, D); c.restore(); }
    if (m.top === 'dish') { c.save(); c.translate(-2, -7); c.rotate(-0.6 + s * 0.2); c.beginPath(); c.arc(0, -5, 7, 0.1, Math.PI - 0.1); c.fillStyle = m.b; c.fill(); line(c, '#ff5d73', 1.2, 0, 0, 0, -7); el(c, 0, -7.5, 1.4, 1.4, '#ff5d73'); c.restore(); }
    // body
    const A = m.a;
    if (m.body === 'ball') { el(c, 0, 0, 8.6, 8.2, A); el(c, 0, 4.5, 6.5, 3, dk + '55'); }
    if (m.body === 'blob') { c.beginPath(); c.moveTo(-8, 6); c.bezierCurveTo(-11, -5, -5, -9, 0, -8); c.bezierCurveTo(7, -9, 10, -3, 8, 6); c.quadraticCurveTo(0, 9, -8, 6); c.fillStyle = A; c.fill(); el(c, 0, 5, 6, 2, dk + '55'); }
    if (m.body === 'slab') { rr(c, -5.5, -11, 11, 12, 5, A); rr(c, -6.5, -2, 13, 8, 4, A); el(c, 0, -1.5, 5, 3, dk + '66'); }
    if (m.body === 'sack') { c.beginPath(); c.moveTo(-3, -7); c.bezierCurveTo(-13, -2, -11, 8, 0, 8); c.bezierCurveTo(11, 8, 13, -2, 3, -7); c.fillStyle = A; c.fill(); poly(c, A, -3, -6, -6, -12, -1.5, -10, 1, -13, 2.5, -10, 6, -12, 3, -6); line(c, m.b, 1.8, -3.4, -6.6, 3.4, -6.6); }
    if (m.body === 'cube') { c.save(); c.transform(1, 0, s * 0.08, 1, 0, 0); c.globalAlpha *= 0.85; rr(c, -8.5, -9, 17, 17, 3, A); c.globalAlpha /= 0.85; line(c, '#ffffff99', 1.4, -6, -6.5, 2, -6.5); c.restore(); }
    if (m.body === 'shell') { el(c, -2, 1, 8.5, 7.5, A); c.beginPath(); for (let i = 0; i < 26; i++) { const a = i * 0.42, r = 6.4 - i * 0.23; c.lineTo(-2 + Math.cos(a) * r, 1 + Math.sin(a) * r * 0.9); } c.strokeStyle = dk; c.lineWidth = 1.5; c.stroke(); }
    if (m.body === 'hand') { for (let i = 0; i < 4; i++) { const x = -6 + i * 4, h = [7, 10, 10.5, 8][i] + Math.sin(f * TAU + i) * 1.2; rr(c, x - 1.8, -h, 3.7, h + 2, 1.8, A); eye(c, x, -h + 2, 1.6); } rr(c, -8, -3, 16, 10, 4, A); rr(c, 6, -2, 6, 3.6, 1.8, A); rr(c, -8, 4, 16, 3, 1.5, dk); }
    if (m.body === 'muff') { c.beginPath(); c.arc(0, -2, 8, Math.PI * 1.1, -0.1 * Math.PI); c.strokeStyle = dk; c.lineWidth = 2.4; c.stroke(); el(c, 0, 1, 5.6, 6.6, A); for (const d of [-1, 1]) { el(c, d * 7, 1, 3.6, 5, dk); el(c, d * 7.6, 0, 1.4, 2.4, A); } line(c, dk, 1.4, -2, 3.5, 2, 3.5); line(c, dk, 1, 0, 2, 0, 5); }
    // faces
    if (m.eyes === 'big') { el(c, 0.6, -0.5, 6, 6, '#fff'); el(c, 1.8 + s * 0.6, -0.3, 3.7, 3.7, m.b); el(c, 2.2 + s * 0.6, -0.3, 1.9, 1.9, D); el(c, 1, -2, 1, 1, '#fff'); }
    if (m.eyes === 'two') { const y = m.body === 'slab' ? -7 : -3; eye(c, -2.8, y, 2.4); eye(c, 3, y - 0.6, 3); }
    if (m.eyes === 'three') { eye(c, -4, -2, 2.1); eye(c, 0.3, -4.2, 2.7); eye(c, 4.6, -2, 2.1); }
    if (m.eyes === 'stalk') for (const x of [6, 10]) { line(c, m.b, 1.8, x - 1, 4, x, -4 + s); eye(c, x, -5 + s, 2.1); }
    if (m.eyes === 'fish') { line(c, '#fffdf0', 1.4, -5, 1, 4, 1); for (const x of [-3, -0.5, 2]) line(c, '#fffdf0', 1, x, -1.6, x, 3.6); poly(c, '#fffdf0', -5, 1, -7, -1.5, -7, 3.5); eye(c, 4.8, 0.6, 2.4); }
    if (m.mouth === 'teeth') { rr(c, -6.5, -1.5, 13, 6, 2.5, '#2a0f18'); for (let i = 0; i < 4; i++) { poly(c, '#fff', -6 + i * 3, -1.5, -3 + i * 3, -1.5, -4.5 + i * 3, 1.6 + s * 0.4); poly(c, '#fff', -5 + i * 3, 4.5, -2.4 + i * 3, 4.5, -3.7 + i * 3, 1.8 - s * 0.4); } }
    if (m.mouth === 'grin') { const y = m.body === 'cube' ? 5.6 : 2; line(c, D, 1.3, -3, y, 0, y + 1.6, 3.6, y); }
    if (m.mouth === 'grid') { rr(c, -3.6, 0.5, 7.4, 3.4, 1, D); line(c, m.a, 0.8, -1, 1, -1, 3.6); line(c, m.a, 0.8, 1.6, 1, 1.6, 3.6); }
    if (m.mouth === 'tongue') { el(c, 1, 2, 4, 2, D); c.beginPath(); c.moveTo(1, 2); c.quadraticCurveTo(9, 3 + s, 12, 0 + s * 2); c.strokeStyle = m.b; c.lineWidth = 2.8; c.lineCap = 'round'; c.stroke(); }
    if (m.mouth === 'beak') poly(c, '#ffb93a', 3, -1, 10.5, 1.4 + s * 0.4, 3, 3.6);
    if (m.mouth === 'fang') { el(c, 0.4, 3, 4, 1.9, D); poly(c, '#fff', -2.6, 2, -0.8, 2, -1.7, 6); poly(c, '#fff', 1.6, 2, 3.4, 2, 2.5, 6); }
    if (m.top === 'knee') { el(c, 0, -2, 3.2, 2.2, dk + '99'); }
    if (m.top === 'clock') { line(c, m.b, 1.4, 0, 6, s * 5, 13); el(c, s * 5, 13, 2.4, 2.4, m.b); el(c, 0, -8.6, 3.4, 3.4, m.b); line(c, D, 0.9, 0, -8.6, 0, -11); line(c, D, 0.9, 0, -8.6, 1.6, -8.6); }
    c.restore();
    if (o.shield) { c.beginPath(); c.arc(0, -1, 12.5, 0, TAU); c.strokeStyle = '#bff3ffcc'; c.lineWidth = 1.4; c.stroke(); c.fillStyle = '#bff3ff22'; c.fill(); }
    if (o.armour) { c.beginPath(); c.moveTo(-8.5, -3); c.quadraticCurveTo(0, -14, 8.5, -3); c.strokeStyle = '#c9ced8'; c.lineWidth = 3; c.stroke(); for (const x of [-6, 0, 6]) el(c, x, x ? -6 : -8.6, 0.9, 0.9, '#5d6472'); }
    if (o.fog) { el(c, -5, 6, 4, 2.4, '#ffffff55'); el(c, 4, 7, 5, 2.6, '#ffffff55'); }
  }
  // The final creature: linked pale segments, the first one wears the face
  function bossPart(c, T, head, f) {
    const s = Math.sin(f * TAU);
    if (!head) { el(c, 0, 0, 10.5, 9 + s * 0.6, '#efe7ee'); el(c, 0, 5, 8, 3, '#b9a9bd77'); for (const d of [-1, 1]) line(c, '#cbbccf', 2.4, d * 6, 6, d * (8 + s), 11); el(c, -3, -4, 3, 1.6, '#ffffff'); return; }
    el(c, 0, -2, 13, 12, '#f8f2f7'); el(c, 0, 6, 10, 4, '#b9a9bd77');
    for (const d of [-1, 1]) { line(c, '#2a2130', 1.6, d * 7, -4, d * 3, -3.4); line(c, '#2a2130', 1.2, d * 7, -4, d * 8.5, -6); }
    for (let i = -2; i <= 2; i++) poly(c, T.hot, i * 5 - 2, -11 + Math.abs(i), i * 5, -17 + Math.abs(i) + s, i * 5 + 2, -11 + Math.abs(i));
    el(c, 0, 4, 2.6, 2, '#2a2130'); rr(c, -1.6, -1 + s * 0.5, 3.6, 13, 1.8, '#e2cfdd'); rr(c, -1, -0.6 + s * 0.5, 2.4, 3, 1.2, '#fff');
  }
  // A beaten monster marches on as a note
  function note(c, col, f) { const y = Math.sin(f * TAU) * 1.5; el(c, -2, 4 + y, 3.4, 2.5, col, -0.4); line(c, col, 1.5, 1, 3.5 + y, 1, -6 + y); c.beginPath(); c.moveTo(1, -6 + y); c.quadraticCurveTo(6, -4 + y, 5, 1 + y); c.stroke(); }

  // A tower in a box 18 wide, base at y = 9. k = 0..1 recoil
  function tower(c, ti, i, level, k) {
    const T = THEMES[ti], col = T.cols[i];
    c.save(); c.translate(0, 9); c.scale(1 + k * 0.16, 1 - k * 0.2); c.translate(0, -9);
    el(c, 1, 9, 9, 2.6, '#00000044');
    if (ti === 0) {
      poly(c, '#a79f97', -7, 9, -6, -2, 6, -2, 7, 9); poly(c, '#857c75', 2, 9, 2, -2, 6, -2, 7, 9);
      for (const x of [-7.5, -2.2, 3]) rr(c, x, -6, 4.4, 5, 0.6, x > 0 ? '#968d85' : '#b9b1a8'); rr(c, -7.5, -3, 15, 3, 0.5, col); rr(c, -6.2, 0, 12.4, 1.2, 0, '#0003');
      rr(c, -2, 3, 4, 6, 2, '#3a2a22'); line(c, '#5a4636', 1.2, 0, -5, 0, -13);
      if (i % 4 === 0) poly(c, col, 0, -13, 8, -10.5, 0, -8); else if (i % 4 === 1) { rr(c, 0, -13, 7.5, 5.4, 0.6, col); } else if (i % 4 === 2) poly(c, col, 0, -13, 8, -13, 5.4, -10.4, 8, -7.8, 0, -7.8); else { el(c, 0, -11, 4.2, 4.2, col); el(c, -1.2, -12.4, 1.2, 1.2, '#fff9'); }
      if (i > 3) el(c, 0, 0.6, 2.4, 2.4, col);
    } else if (ti === 1) {
      poly(c, '#59629a', -8, 9, -5.5, 3, 5.5, 3, 8, 9); poly(c, '#7d88c4', -8, 9, -5.5, 3, 0, 3, -1, 9); rr(c, -6.5, 0, 13, 4, 2, '#aab4e6');
      if (i % 3 === 0) { c.beginPath(); c.arc(0, 0, 6, Math.PI, 0); c.fillStyle = col; c.fill(); el(c, -2, -3, 1.6, 1.1, '#fffb', -0.5); line(c, '#dfe6ff', 1.6, 0, -6, 0, -11); el(c, 0, -11.5, 1.8, 1.8, col); }
      else if (i % 3 === 1) { rr(c, -3.6, -9, 7.2, 10, 1.6, '#dfe6ff'); rr(c, -4.6, -11, 9.2, 3.4, 1.2, col); el(c, 0, -3, 2.1, 2.1, col); }
      else { for (const d of [-1, 1]) line(c, '#dfe6ff', 1.8, d * 4, 0, d * 5, -10); el(c, 0, -6, 3.6, 3.6, col); el(c, -1, -7, 1.1, 1.1, '#fffb'); line(c, col, 1, -4.6, -9.5, 4.6, -9.5); }
    } else if (ti === 2) {
      el(c, 0, 7, 8.5, 3.4, '#8d6f86'); el(c, -3, 6, 4, 2.4, '#a98aa2');
      if (i % 4 === 0) { for (const [x, y, r] of [[-3, 0, 4], [3.5, -3, 3.4], [-1, -8, 2.6]]) { el(c, x, y, r, r, col + 'bb'); el(c, x - r * 0.3, y - r * 0.4, r * 0.25, r * 0.25, '#fff'); } }
      else if (i % 4 === 1) { c.beginPath(); c.moveTo(-8, 3); c.quadraticCurveTo(0, 10, 8, 3); c.quadraticCurveTo(0, 0, -8, 3); c.fillStyle = '#fff1e0'; c.fill(); c.beginPath(); c.moveTo(-8, 2); c.quadraticCurveTo(-6, -11, 0, -11); c.quadraticCurveTo(6, -11, 8, 2); c.fillStyle = col; c.fill(); for (const x of [-4, 0, 4]) line(c, '#ffffff66', 1, x * 0.4, -9.5, x * 1.3, 0.5); }
      else if (i % 4 === 2) { for (const x of [-5, 0, 5]) { line(c, col, 3.2, x * 0.5, 6, x, -3 - (x ? 0 : 4)); el(c, x, -4 - (x ? 0 : 4), 2.6, 2.6, col); el(c, x, -4.6 - (x ? 0 : 4), 1.1, 1.1, '#fff8'); } }
      else { for (let n = 0; n < 5; n++) { const a = Math.PI + (n + 0.5) * Math.PI / 5; line(c, col, 2.6, 0, 5, Math.cos(a) * 8, 3 + Math.sin(a) * 12); } el(c, 0, 1, 3.2, 3.2, '#fff8ea'); }
    } else {
      line(c, '#7cc04a', 2.4, 0, 9, 0, -3); poly(c, '#7cc04a', 0, 7, -8, 3, -5, 8); poly(c, '#5f9e36', 0, 6, 8, 2, 5, 8);
      if (i % 4 === 0) { for (let n = 0; n < 6 + i; n++) { const a = n * TAU / (6 + i); el(c, Math.cos(a) * 4.6, -5 + Math.sin(a) * 4.6, 2.6, 1.8, col, a); } el(c, 0, -5, 2.9, 2.9, '#8a4a1f'); }
      else if (i % 4 === 1) { el(c, 0, -3, 7.6, 6.4, col); for (const x of [-3.4, 0, 3.4]) { c.beginPath(); c.ellipse(0, -3, Math.abs(x) + 0.6, 6.2, 0, 0, TAU); c.strokeStyle = '#0002'; c.lineWidth = 1; c.stroke(); } line(c, '#5f9e36', 2, 0, -9, 2, -12); }
      else if (i % 4 === 2) { poly(c, col, -7, -10, 0, -1, 7, -10, 4, 1, -4, 1); poly(c, '#fff', -5, -7.4, -3.4, -5.4, -4.6, -4); poly(c, '#fff', 5, -7.4, 3.4, -5.4, 4.6, -4); el(c, 0, -7.6, 2, 2, '#ffe9a8'); }
      else { for (const a of [0, TAU / 6, TAU / 3]) line(c, col, 1.1, -Math.cos(a) * 8, -5 - Math.sin(a) * 8, Math.cos(a) * 8, -5 + Math.sin(a) * 8); for (const r of [3, 5.6]) { c.beginPath(); for (let n = 0; n <= 6; n++) c.lineTo(Math.cos(n * TAU / 6) * r, -5 + Math.sin(n * TAU / 6) * r); c.strokeStyle = col; c.lineWidth = 0.9; c.stroke(); } el(c, 0, -5, 1.8, 1.8, T.hot); }
    }
    c.restore();
    for (let n = 1; n < level; n++) { el(c, -7 + n * 4 - 2, 9.4, 1.6, 1.6, T.hot); }
  }
  function castle(c, ti, hearts, pulse) { // at the last square; feet at y = 12
    const T = THEMES[ti], hurt = hearts < 4 ? '#ff6a5a' : T.hot;
    el(c, 0, 12, 11, 2.6, '#0004');
    if (ti === 0) { for (const x of [-10, 4]) { rr(c, x, -8, 6, 20, 0.6, '#cfc7bd'); poly(c, '#c0453f', x - 1, -8, x + 3, -16, x + 7, -8); } rr(c, -6, -3, 12, 15, 0, '#b7aea4'); for (const x of [-6, -1.8, 2.4]) rr(c, x, -6, 3.4, 4, 0, '#b7aea4'); rr(c, -3, 4, 6, 8, 3, '#3a2a22'); for (const x of [-7, 7]) el(c, x, -2, 1.4 + pulse * 0.6, 2, hurt); }
    if (ti === 1) { poly(c, '#59629a', -10, 12, -6, 0, 6, 0, 10, 12); el(c, 0, -5, 8.5, 8.5, '#dfe6ff'); el(c, 0, -5, 5.6 + pulse, 5.6 + pulse, hurt); el(c, -2, -7.4, 1.6, 1.2, '#fff'); line(c, '#aab4e6', 2, -10, 12, -8.5, -12); line(c, '#aab4e6', 2, 10, 12, 8.5, -12); }
    if (ti === 2) { for (const x of [-7.5, 0, 7.5]) { rr(c, x - 2, -6 - (x ? 0 : 3), 4, 18, 1, '#fff1e0'); el(c, x, -7 - (x ? 0 : 3), 3.6, 4, x ? '#ff9fb5' : '#ffd0a6'); } poly(c, '#ffe6cf', -11, 12, -9, 5, 9, 5, 11, 12); el(c, 0, 9, 2.4 + pulse * 0.7, 2.4 + pulse * 0.7, hurt); }
    if (ti === 3) { line(c, '#7cc04a', 3, 0, 12, 0, -3); poly(c, '#7cc04a', 0, 10, -10, 5, -7, 12); poly(c, '#5f9e36', 0, 9, 10, 4, 7, 12); for (let n = 0; n < 9; n++) { const a = n * TAU / 9; el(c, Math.cos(a) * 7, -6 + Math.sin(a) * 7, 4.2, 2.8, n % 2 ? '#ffd1e2' : '#fff0f6', a); } el(c, 0, -6, 4.2 + pulse * 0.8, 4.2 + pulse * 0.8, hurt); el(c, -1.4, -6.6, 0.7, 0.9, '#3a2030'); el(c, 1.6, -6.6, 0.7, 0.9, '#3a2030'); line(c, '#3a2030', 0.8, -1.2, -4.4, 0.2, -3.8, 1.5, -4.4); }
  }
  // Static map, drawn once per theme and size
  function map(c, ti, C, X, Y) {
    const T = THEMES[ti]; let r = 7 + ti; const rnd = () => (r = (r * 16807) % 2147483647) / 2147483647;
    for (let i = 0; i < 9; i++) rnd();
    c.fillStyle = T.ground; c.fillRect(0, 0, 240, 240);
    for (let i = 0; i < 34; i++) el(c, rnd() * 240, 20 + rnd() * 180, 8 + rnd() * 22, 4 + rnd() * 9, T.ground2 + '88');
    const pathTo = () => { c.beginPath(); c.moveTo(-12, Y(1)); for (const [x, y] of C.PATH) c.lineTo(X(x), Y(y)); c.lineTo(X(0), Y(7)); };
    c.lineJoin = 'round'; c.lineCap = 'round';
    c.save(); c.translate(0, 2); pathTo(); c.strokeStyle = '#0004'; c.lineWidth = 19; c.stroke(); c.restore();
    pathTo(); c.strokeStyle = T.edge; c.lineWidth = 18; c.stroke(); pathTo(); c.strokeStyle = T.path; c.lineWidth = 15; c.stroke();
    C.PATH.forEach(([x, y], i) => { if (i % 4 === 0) el(c, X(x), Y(y), 2.2, 2.2, T.edge); else el(c, X(x), Y(y), 1, 1, T.dash); });
    // Every space is plain ground until something is built there: only its own grass, dust, sand or lawn
    for (let y = 0; y < 9; y++) for (let x = 0; x < 12; x++) {
      if (C.PATH.some(p => p[0] === x && p[1] === y)) continue;
      const cx = X(x), cy = Y(y);
      if ((x + y) % 2) { c.globalAlpha = 0.35; c.fillStyle = T.ground2; rr(c, cx - 10, cy - 10, 20, 20, 5, T.ground2); c.globalAlpha = 1; }
      const n = [5, 4, 3, 9][ti];
      for (let i = 0; i < n; i++) {
        const a = cx - 8 + rnd() * 16, b = cy - 6 + rnd() * 14, h = rnd();
        if (ti === 0) { line(c, h < 0.5 ? '#5c9450' : '#33592f', 1, a - 1.2, b - 2.4, a, b, a + 1.6, b - 2.8); }
        if (ti === 1) { if (h < 0.35) { el(c, a, b, 2.6, 1.5, '#15112f'); el(c, a, b + 0.5, 2.2, 1, '#2f2a6b'); } else el(c, a, b, 0.7, 0.7, h < 0.7 ? '#5a56b0' : '#8f8be0'); }
        if (ti === 2) { c.beginPath(); c.moveTo(a - 4, b); c.quadraticCurveTo(a - 2, b - 1.8, a, b); c.quadraticCurveTo(a + 2, b + 1.8, a + 4, b); c.strokeStyle = h < 0.5 ? '#1f7f9f' : '#0b4d68'; c.lineWidth = 1; c.stroke(); }
        if (ti === 3) { const w = (h - 0.5) * 2.4; line(c, ['#8fce54', '#548f2c', '#a4dc66'][Math.floor(h * 3)], 1.2, a, b + 2, a + w, b - 3.4); }
      }
    }
  }
  return { THEMES, monster, bossPart, note, tower, castle, map, el, rr, line, poly };
})();
if (typeof module !== 'undefined') module.exports = Art;
