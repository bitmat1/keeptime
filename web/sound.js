// Keep Time - sound engines, built on Web Audio. SPDX-License-Identifier: MPL-2.0
// On the FM-1 these map to the Felucca engines of the same name.
'use strict';
const Sound = (() => {
  // Saved by number: add presets at the end, never reorder. The same lists as the firmware's app/dsp/engine.c
  const ENGINES = [
    { n: 'DRUM', p: ['Kick', 'Snare', 'Hi-hat', 'Tom', 'Deep kick', 'Rimshot', 'Clap', 'Open hat', 'Cowbell', 'Conga', 'Woodblock', 'Shaker'] },
    { n: 'ANALOG', p: ['Bass', 'Square', 'Pad', 'Acid', 'Brass', 'Sub', 'Strings', 'Stab'] },
    { n: 'FM6', p: ['Bell', 'E-piano', 'Brass', 'Wood', 'Organ', 'Glass', 'Bass', 'Gong'] },
    { n: 'PHYS', p: ['String', 'Marimba', 'Harp', 'Koto', 'Kalimba', 'Glocken', 'Banjo', 'Upright'] },
    { n: 'VOICE', p: ['Aah', 'Ooh', 'Eeh', 'Yoi', 'Oh', 'Choir', 'Wow', 'Robot'] },
    { n: 'LOFI', p: ['Pulse', 'Triangle', 'Zap', 'Arcade', 'Chirp', 'Coin', 'Minor', 'Crunch'] },
    { n: 'GRAIN', p: ['Cloud', 'Breath', 'Shimmer', 'Rain', 'Bubbles', 'Swarm', 'Frost', 'Wind'] },
    { n: 'PHASE', p: ['Lead', 'Reso', 'Clav', 'Sweep', 'Nasal', 'Bite', 'Hollow', 'Growl'] }];
  const DRUM_NOTE = [48, 60, 72, 48, 48, 72, 60, 72, 72, 60, 72, 72]; // the note each drum is tuned at
  let ctx, master, comp, echoIn, verbIn, conv, noise, live = [], vol = 0.8, analyser;
  const curves = {}, strings = {};
  const hz = n => 440 * 2 ** ((n - 69) / 12);
  function init(room) {
    const AC = window.AudioContext || window.webkitAudioContext;
    try { if (navigator.audioSession) navigator.audioSession.type = 'playback'; } catch (e) { /* older iOS */ }
    ctx = new AC({ latencyHint: 'interactive' });
    master = ctx.createGain(); master.gain.value = vol;
    comp = ctx.createDynamicsCompressor(); comp.threshold.value = -16; comp.ratio.value = 5; comp.attack.value = 0.004; comp.release.value = 0.16;
    master.connect(comp); comp.connect(ctx.destination);
    noise = ctx.createBuffer(1, ctx.sampleRate * 2, ctx.sampleRate); const d = noise.getChannelData(0); for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
    echoIn = ctx.createGain(); const dl = ctx.createDelay(1.5), fb = ctx.createGain(), lp = ctx.createBiquadFilter(); dl.delayTime.value = 0.4; fb.gain.value = 0.38; lp.type = 'lowpass'; lp.frequency.value = 2600;
    echoIn.connect(dl); dl.connect(lp); lp.connect(fb); fb.connect(dl); lp.connect(master); echoIn.dl = dl;
    verbIn = ctx.createGain(); conv = ctx.createConvolver(); verbIn.connect(conv); conv.connect(master); setRoom(room);
    return ctx;
  }
  function setRoom(sec) { if (!ctx) return; const n = Math.floor(ctx.sampleRate * sec), b = ctx.createBuffer(2, n, ctx.sampleRate); for (let c = 0; c < 2; c++) { const d = b.getChannelData(c); let q = 0; for (let i = 0; i < n; i++) { q += ((Math.random() * 2 - 1) - q) * 0.45; d[i] = q * (1 - i / n) ** 2.6; } } conv.buffer = b; }
  const setTempo = bpm => { if (ctx) echoIn.dl.delayTime.setTargetAtTime(45 / bpm, ctx.currentTime, 0.05); };
  const setVol = v => { vol = v; if (master) master.gain.setTargetAtTime(v, ctx.currentTime, 0.02); };
  function shaper(a) { const k = Math.round(a / 10); if (!curves[k]) { const c = new Float32Array(513), g = 1 + k * 1.6; for (let i = 0; i < 513; i++) c[i] = Math.tanh((i / 256 - 1) * g) / Math.tanh(g); curves[k] = c; } const w = ctx.createWaveShaper(); w.curve = curves[k]; return w; }
  function string(note, bright, long) { // plucked string, computed once and kept
    const key = note + '/' + bright + '/' + long; if (strings[key]) return strings[key];
    const sr = ctx.sampleRate, f = hz(note), N = Math.max(2, Math.floor(sr / f)), len = Math.floor(sr * 1.8), b = ctx.createBuffer(1, len, sr), d = b.getChannelData(0), buf = new Float32Array(N); let p = 0;
    for (let i = 0; i < N; i++) { p += ((Math.random() * 2 - 1) - p) * bright; buf[i] = p / Math.sqrt(bright); }
    const g = 0.5 ** (1 / (f * long)); let j = 0; for (let i = 0; i < len; i++) { const n = (j + 1) % N; d[i] = buf[j]; buf[j] = (buf[j] + buf[n]) * 0.5 * g; j = n; }
    b.tune = f / (sr / (N + 0.5)); return (strings[key] = b);
  }
  // Play tower t's sound. vel 0..1
  function play(t, note, when, vel = 1) {
    if (!ctx) return;
    when = Math.max(when, ctx.currentTime + 0.002);
    live = live.filter(v => v.end > when);
    if (live.length >= 12) { const q = live.reduce((a, b) => a.vel < b.vel ? a : b); if (q.vel > vel) return; try { q.g.gain.cancelScheduledValues(when); q.g.gain.setTargetAtTime(0, when, 0.008); } catch (e) { /* gone */ } live.splice(live.indexOf(q), 1); }
    const { engine: E, preset: P } = t, f = hz(note);
    const dec = 0.05 + (t.decay / 100) ** 2 * 2.2; let atk = 0.002 + (t.attack / 100) ** 2 * 0.6; const hold = (t.sustain / 100) * 0.4;
    const out = ctx.createGain(), filt = ctx.createBiquadFilter(), pan = ctx.createStereoPanner(), src = [];
    let len = dec, peak = 0.42, slow = 0; // slow: the least attack, seconds
    filt.type = 'lowpass'; const cut = Math.min(18000, 180 * 2 ** (t.tone / 100 * 6.6)); filt.frequency.value = cut; filt.Q.value = 0.8;
    const osc = (type, fr, g = 1, to = filt) => { const o = ctx.createOscillator(), a = ctx.createGain(); o.type = type; o.frequency.value = fr; a.gain.value = g; o.connect(a); a.connect(to); src.push(o); return [o, a]; };
    const hiss = (g, type, fr, q, to = filt) => { const n = ctx.createBufferSource(), b = ctx.createBiquadFilter(), a = ctx.createGain(); n.buffer = noise; n.loop = true; n.loopStart = Math.random(); b.type = type; b.frequency.value = fr; b.Q.value = q; a.gain.value = g; n.connect(b); b.connect(a); a.connect(to); src.push(n); return [n, a, b]; };
    const fall = (p, a, b, s) => { p.setValueAtTime(Math.max(a, 1e-4), when); p.exponentialRampToValueAtTime(Math.max(b, 1e-4), when + s); };
    const punch = t.punch / 100;
    if (E === 0) {
      if (P === 0) { const b = 48 * 2 ** ((note - 48) / 24); const [o] = osc('sine', b); fall(o.frequency, b * (2 + punch * 6), b, 0.05 + punch * 0.05); const [, a] = hiss(0.25, 'highpass', 3000, 0.5); fall(a.gain, 0.3, 1e-4, 0.015); len = 0.12 + dec * 0.55; peak = 0.95; }
      if (P === 1) { const b = 185 * 2 ** ((note - 60) / 24); const [o, a] = osc('triangle', b, 0.8); fall(o.frequency, b * (1 + punch), b, 0.04); fall(a.gain, 0.8, 1e-3, 0.1); hiss(0.9, 'highpass', 1300, 0.6); len = 0.08 + dec * 0.3; peak = 0.55; }
      if (P === 2) { filt.frequency.value = Math.min(18000, cut * 4); for (const r of [1, 1.34, 1.79]) osc('square', 3300 * r * 2 ** ((note - 72) / 24), 0.1, filt); hiss(0.7, 'highpass', 7500, 0.7); len = 0.03 + dec * 0.16; peak = 0.3; }
      if (P === 3) { const b = f * 0.75; const [o] = osc('sine', b); fall(o.frequency, b * (1.3 + punch), b, 0.09); hiss(0.08, 'bandpass', 900, 1); len = 0.12 + dec * 0.6; peak = 0.7; }
      if (P === 4) { const b = 41 * 2 ** ((note - 48) / 24), [o] = osc('sine', b); fall(o.frequency, b * (1.6 + punch * 2.4), b, 0.06); len = 0.35 + dec * 1.1; peak = 0.95; }
      if (P >= 5) {
        const b = 2 ** ((note - DRUM_NOTE[P]) / 24), hi = Math.min(18000, cut * 4), die = (g, v, s) => fall(g.gain, v, v * 0.002, s); filt.frequency.value = hi;
        if (P === 5) { osc('triangle', 820 * b, 0.7); die(osc('square', 1205 * b, 0.2)[1], 0.2, 0.04); die(hiss(0.5, 'highpass', 3000, 0.6)[1], 0.5, 0.015); len = 0.04 + dec * 0.06; peak = 0.55; }
        if (P === 6) { const [, a] = hiss(0, 'bandpass', 1500 * b, 1.3), d = 0.12 + dec * 0.25; for (let i = 0; i < 4; i++) { const s = when + i * 0.011; a.gain.setValueAtTime(2.6, s); a.gain.exponentialRampToValueAtTime(i < 3 ? 0.25 : 0.004, s + (i < 3 ? 0.0105 : d)); } len = 0.15 + dec * 0.35; peak = 0.6; }
        if (P === 7) { for (const r of [3300, 4422, 5907]) osc('square', r * b, 0.1); hiss(0.7, 'highpass', 7000, 0.7); len = 0.2 + dec * 0.6; peak = 0.26; }
        if (P === 8) { filt.frequency.value = Math.min(9000, cut * 2); osc('square', 540 * b, 0.5); osc('square', 800 * b, 0.45); len = 0.08 + dec * 0.3; peak = 0.36; }
        if (P === 9) { filt.frequency.value = cut; const [o] = osc('sine', 208 * b); fall(o.frequency, 208 * b * (1.1 + punch * 0.5), 208 * b, 0.03); die(osc('triangle', 330 * b, 0.25)[1], 0.25, 0.05); die(hiss(0.5, 'bandpass', 1900, 1)[1], 0.5, 0.012); len = 0.08 + dec * 0.35; peak = 0.75; }
        if (P === 10) { const [o] = osc('sine', 1050 * b); fall(o.frequency, 1050 * b * (1.05 + punch * 0.4), 1050 * b, 0.01); die(osc('sine', 1610 * b, 0.4)[1], 0.4, 0.04); len = 0.05 + dec * 0.08; peak = 0.6; }
        if (P === 11) { filt.frequency.value = 16000; hiss(2.2, 'bandpass', 6500 * b, 1.2); len = 0.05 + dec * 0.14; peak = 0.45; slow = 0.018; }
      }
    } else if (E === 1) {
      filt.Q.value = P === 3 ? 13 : 3; const top = Math.min(18000, cut * (0.8 + punch * 3)); fall(filt.frequency, top, Math.max(90, cut * 0.35), 0.08 + dec * 0.5);
      if (P === 0) { osc('sawtooth', f, 0.6); osc('sine', f / 2, 0.7); } if (P === 1) { osc('square', f, 0.5); osc('square', f * 1.005, 0.3); } if (P === 3) osc('sawtooth', f, 0.8);
      if (P === 2) { for (const r of [0.995, 1, 1.006, 1.5]) osc('sawtooth', f * r, r > 1.4 ? 0.15 : 0.28); len = dec * 1.4; }
      if (P > 3) filt.frequency.cancelScheduledValues(when);
      if (P === 4) { osc('sawtooth', f * 0.997, 0.45); osc('sawtooth', f * 1.003, 0.45); filt.Q.value = 2; fall(filt.frequency, cut * 0.35, Math.min(18000, cut * (1.2 + punch)), 0.1); len = dec * 1.1; slow = 0.02; }
      if (P === 5) { osc('sine', f, 0.8); osc('sine', f / 2, 0.5); osc('triangle', f * 2, 0.1); filt.Q.value = 0.8; filt.frequency.setValueAtTime(cut, when); peak = 0.5; }
      if (P === 6) { for (const r of [0.993, 1, 1.007, 2]) osc('sawtooth', f * r, r > 1.4 ? 0.14 : 0.26); filt.Q.value = 0.9; fall(filt.frequency, Math.min(18000, cut * 1.2), cut * 0.8, 0.4); len = dec * 1.7; slow = 0.09; }
      if (P === 7) { osc('sawtooth', f, 0.45); osc('sawtooth', f * 1.4983, 0.35); osc('square', f / 2, 0.25); filt.Q.value = 2.4; fall(filt.frequency, Math.min(18000, cut * (1.5 + punch * 4)), cut * 0.4, 0.07); len = 0.05 + dec * 0.45; }
    } else if (E === 2) {
      const [ratio, idx, md, car] = [[3.5, 3, 0.5, 1], [1, 2.2, 0.25, 1], [1, 4, 0.6, 1], [2.76, 5, 0.05, 1], [2, 0.9, 3, 1], [5, 1.6, 0.3, 1], [2, 3.4, 0.12, 1], [1.41, 5, 1.4, 1]][P]; const [o] = osc('sine', f * car); const m = ctx.createOscillator(), a = ctx.createGain(); m.frequency.value = f * ratio; fall(a.gain, f * ratio * idx * (0.2 + t.tone / 70), f * 0.05, md + dec * md); m.connect(a); a.connect(o.frequency); src.push(m); if (P === 1) osc('sine', f * 14, 0.03); if (P === 4) { osc('sine', f / 2, 0.35); osc('sine', f * 3, 0.2); peak = 0.36; } if (P === 6) osc('sine', f / 2, 0.4); filt.frequency.value = 16000; len = [1.6, 1, 1, 1, 1.2, 1.4, 0.8, 2][P] * dec + 0.05;
    } else if (E === 3) {
      if (P === 1) { osc('sine', f, 0.9); const [, a] = osc('sine', f * 3.93, 0.5); fall(a.gain, 0.5, 1e-4, 0.12); const [, b] = osc('sine', f * 9.2, 0.2); fall(b.gain, 0.2, 1e-4, 0.03); }
      else if (P === 4) { osc('sine', f, 0.9); fall(osc('sine', f * 5.4, 0.35)[1].gain, 0.35, 1e-4, 0.07); fall(hiss(0.3, 'bandpass', 2500, 1)[1].gain, 0.3, 1e-4, 0.01); }
      else if (P === 5) { osc('sine', f, 0.7); fall(osc('sine', f * 2.76, 0.45)[1].gain, 0.45, 1e-3, 0.6); fall(osc('sine', f * 5.4, 0.3)[1].gain, 0.3, 1e-3, 0.2); filt.frequency.value = 16000; }
      else { const b = string(note, [0.5, 0, 0.25, 0.95, 0, 0, 0.98, 0.16][P], [0.5, 0, 0.9, 0.28, 0, 0, 0.12, 0.4][P]), n = ctx.createBufferSource(); n.buffer = b; n.playbackRate.value = b.tune; n.connect(filt); src.push(n); peak = P === 7 ? 0.6 : 0.75; if (P === 7) fall(osc('sine', f, 0.3)[1].gain, 0.3, 3e-3, 0.4); } len = 0.1 + dec * (P === 5 ? 1.8 : P === 6 ? 0.7 : 1.3);
    } else if (E === 4) {
      const F = [[730, 1090, 2440], [300, 870, 2240], [270, 2290, 3010], [270, 1900, 2800], [470, 800, 2700], [650, 1080, 2650], [300, 870, 2240], [520, 1700, 2500]][P]; const bus = ctx.createGain(); if (P === 7) { osc('square', f, 0.5, bus); osc('square', f * 1.4983, 0.25, bus); } else { osc('sawtooth', f, 0.5, bus); osc('sawtooth', f * 1.007, 0.4, bus); }
      if (P === 5) { osc('sawtooth', f * 0.994, 0.4, bus); osc('sawtooth', f * 2.003, 0.3, bus); peak = 0.34; slow = 0.06; }
      F.forEach((q, i) => { const b = ctx.createBiquadFilter(), g = ctx.createGain(); b.type = 'bandpass'; b.frequency.value = q; b.Q.value = 9; g.gain.value = [3, 1.7, 0.9][i]; if (P === 3 && i < 2) { b.frequency.setValueAtTime(q, when); b.frequency.linearRampToValueAtTime([500, 900][i], when + 0.12); b.frequency.linearRampToValueAtTime(q, when + 0.32); } if (P === 6 && i < 2) { b.frequency.setValueAtTime(q, when); b.frequency.linearRampToValueAtTime([730, 1090][i], when + 0.2); } bus.connect(b); b.connect(g); g.connect(filt); }); len = 0.12 + dec * (P === 5 ? 1.7 : 1.2);
    } else if (E === 5) {
      if (P === 0) { const [o] = osc('square', f, 0.45); if (punch > 0.55) { o.frequency.setValueAtTime(f / 2, when); o.frequency.setValueAtTime(f, when + 0.035); } } if (P === 1) osc('triangle', f, 1); if (P === 2) { const [o] = osc('square', f, 0.4); fall(o.frequency, f * (3 + punch * 6), f / 2, 0.16); }
      if (P === 3) { const [o] = osc('square', f, 0.4); [1, 1.26, 1.5, 2].forEach((r, i) => o.frequency.setValueAtTime(f * r, when + i * 0.045)); }
      if (P === 4) { const [o] = osc('square', f, 0.4); fall(o.frequency, f * (0.6 - punch * 0.4), f, 0.08); }
      if (P === 5) { for (const [w, v] of [['square', 0.3], ['triangle', 0.4]]) { const [o] = osc(w, f, v); o.frequency.setValueAtTime(f * 0.75, when); o.frequency.setValueAtTime(f, when + 0.07); } len = dec * 1.2; }
      if (P === 6) { const [o] = osc('square', f, 0.4); [1, 1.1892, 1.4983, 2].forEach((r, i) => o.frequency.setValueAtTime(f * r, when + i * 0.045)); }
      if (P === 7) { osc('square', f, 0.35); osc('square', f / 2, 0.2); fall(hiss(1.2, 'bandpass', Math.min(f * 5, 9000), 0.8)[1].gain, 1.2, 1e-3, 0.09); }
    } else if (E === 6) {
      const puff = (type, fr, v, s, d) => { const [o, a] = osc(type, fr, 0); a.gain.setValueAtTime(0, s); a.gain.linearRampToValueAtTime(v, s + 0.01); a.gain.exponentialRampToValueAtTime(v * 0.002, s + d); return o; };
      if (P === 1) hiss(6, 'bandpass', f * 2, 14);
      else if (P === 7) { hiss(5, 'bandpass', f, 6); slow = 0.12; }
      else if (P === 5) { for (let i = 0; i < 4; i++) { const [, a] = osc('sawtooth', f * (0.99 + 0.0065 * i), 0), s = when + 0.01 + i * 0.03; a.gain.setValueAtTime(0, s); a.gain.linearRampToValueAtTime(0.3, s + 0.01); } }
      else if (P === 4) { for (let i = 0; i < 4; i++) { const r = f * (1.6 + (i * 5 & 3) * 0.45 + Math.random() * 0.2), s = when + 0.012 + i * 0.07, o = puff('sine', r, 0.8, s, 0.07 + dec * 0.04); o.frequency.setValueAtTime(r * 0.6, when); o.frequency.exponentialRampToValueAtTime(r, when + 0.3); } }
      else if (P === 6) { [2, 3.01, 4.02, 6.05].forEach((r, i) => puff('sine', f * r, 0.45, when + i * 0.025, 0.5 - i * 0.09 + dec * 0.3)); fall(hiss(0.12, 'highpass', 8000, 0.7)[1].gain, 0.12, 1e-4, 0.12); filt.frequency.value = 16000; }
      else { const n = P === 3 ? 7 : 5; for (let i = 0; i < n; i++) { const r = P === 2 ? [1, 2, 3, 4, 1.5][i] : P === 3 ? 1 + Math.random() * 3 : 1 + (Math.random() - 0.5) * 0.02, [, a] = osc(P === 3 ? 'triangle' : 'sine', f * r, 0); const s = when + i * (P === 3 ? 0.045 : 0.05) + Math.random() * 0.03; a.gain.setValueAtTime(0, s); a.gain.linearRampToValueAtTime(0.5, s + 0.02); a.gain.exponentialRampToValueAtTime(0.001, s + (P === 3 ? 0.07 : 0.3 + dec * 0.4)); } hiss(P === 3 ? 0.03 : 0.12, 'bandpass', f * 3, 3); } len = 0.3 + dec * 1.2;
    } else {
      filt.Q.value = [4, 15, 6, 9, 11, 4, 2, 8][P]; const a = f * [8, 10, 14, 1.5, 4, 24, 5, 1.2][P], b = f * [3, 1.2, 2, 12, 4.5, 4, 1.5, 5][P], k = 0.4 + t.tone / 60; fall(filt.frequency, Math.min(18000, a * k), Math.min(18000, Math.max(80, b * k)), 0.06 + dec * (0.3 + punch * 0.5)); osc(P === 2 || P === 6 ? 'square' : 'sawtooth', f, 0.55); osc('sine', f, 0.3); if (P === 7) osc('square', f / 2, 0.35); if (P === 5) osc('sawtooth', f * 2, 0.25);
    }
    atk = Math.max(atk, slow);
    if (t.vib || t.wob) { const l = ctx.createOscillator(); l.frequency.value = 0.4 * 2 ** (t.rate / 100 * 5); if (t.vib) { const g = ctx.createGain(); g.gain.value = t.vib * 0.9; l.connect(g); for (const s of src) if (s.detune) g.connect(s.detune); } if (t.wob) { const g = ctx.createGain(); g.gain.value = t.wob * 34; l.connect(g); g.connect(filt.detune); } l.start(when); l.stop(when + atk + hold + len + 0.1); }
    peak *= vel * (t.level_ / 75);
    const a0 = when + atk, a1 = a0 + hold, end = a1 + len;
    out.gain.setValueAtTime(0, when); out.gain.linearRampToValueAtTime(peak, a0); out.gain.setValueAtTime(peak, a1); out.gain.exponentialRampToValueAtTime(0.0006, end); out.gain.linearRampToValueAtTime(0, end + 0.01);
    let tail = filt; if (t.drive > 4) { const w = shaper(t.drive); filt.connect(w); tail = w; } tail.connect(out);
    pan.pan.value = (t.pan - 50) / 50; out.connect(pan); pan.connect(master);
    if (t.echo > 2) { const g = ctx.createGain(); g.gain.value = (t.echo / 100) ** 1.3 * 0.9; pan.connect(g); g.connect(echoIn); }
    if (t.verb > 2) { const g = ctx.createGain(); g.gain.value = (t.verb / 100) ** 1.3 * 1.1; pan.connect(g); g.connect(verbIn); }
    for (const s of src) { s.start(when); s.stop(end + 0.03); }
    live.push({ end, vel, g: out });
  }
  const blip = (n, when = 0, v = 0.35, E = 5, P = 1) => play({ engine: E, preset: P, tone: 60, decay: 26, attack: 0, sustain: 0, punch: 20, drive: 0, rate: 0, vib: 0, wob: 0, echo: 0, verb: 14, pan: 50, level_: 60 }, n, ctx ? ctx.currentTime + when : 0, v);
  return { ENGINES, DRUM_NOTE, init, play, blip, setRoom, setTempo, setVol, get ctx() { return ctx; }, get vol() { return vol; } };
})();
