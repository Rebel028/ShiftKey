// Shared helpers (top bar, piano, Block editor).
export const clamp = (x, a, b) => Math.min(b, Math.max(a, x));
export const clone = (o) => JSON.parse(JSON.stringify(o));
export const esc = (s) => String(s).replace(/[&<>"']/g, (c) => `&#${c.charCodeAt(0)};`);
const NN = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
export const noteName = (n) => NN[n % 12] + (Math.floor(n / 12) - 1);
export const isBlack = (n) => [1, 3, 6, 8, 10].includes(n % 12);
export const sgn = (v, d = 0) => (v > 0 ? "+" : v < 0 ? "−" : "±") + Math.abs(v).toFixed(d);

// Breakpoint Curve value at x: segment = last point with t <= x (vertical step takes the after value), u^(2^(3k)).
export function evalShape(sh, x) {
  const p = sh.points, n = p.length;
  if (x <= p[0][0]) return p[0][1];
  if (x >= p[n - 1][0]) return p[n - 1][1];
  let i = 0;
  while (i < n - 2 && x >= p[i + 1][0]) i++;
  const [t0, v0] = p[i], [t1, v1] = p[i + 1];
  if (t1 <= t0) return v1;
  return v0 + (v1 - v0) * Math.pow((x - t0) / (t1 - t0), Math.pow(2, 3 * (sh.tension?.[i] || 0)));
}

// Shape thumbnail; Semitones view mirrors when Amount < 0 (ticket 13).
export function thumb(sh, amt, w, h) {
  const m = amt < 0 ? -1 : 1;
  let d = "";
  for (let i = 0; i <= 30; i++) {
    const t = i / 30;
    d += (i ? "L" : "M") + (t * w).toFixed(1) + " " + (((1 - evalShape(sh, t) * m) / 2) * (h - 2) + 1).toFixed(1);
  }
  return `<svg class="th" width="${w}" height="${h}"><path d="${d}" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round"/></svg>`;
}

// Duration picker grid: [label, num, den], 1/64..1/1 × straight / dotted / triplet (reduced fractions, ticket 10).
const gcd = (a, b) => (b ? gcd(b, a % b) : a);
export const DGRID = [];
for (const b of [64, 32, 16, 8, 4, 2, 1])
  for (const [sfx, nu, de] of [["", 1, b], [".", 3, 2 * b], ["T", 2, 3 * b]]) {
    const g = gcd(nu, de);
    DGRID.push(["1/" + b + sfx, nu / g, de / g]);
  }
export const fmtDur = (d) =>
  d.ms != null ? Math.round(d.ms) + " ms" : d.bars ? d.bars + (d.bars > 1 ? " bars" : " bar")
    : DGRID.find((g) => g[1] === d.num && g[2] === d.den)?.[0] ?? d.num + "/" + d.den;
export const sameDur = (a, b) => !!a && !!b && JSON.stringify(a) === JSON.stringify(b);

console.assert(evalShape({ points: [[0, 0], [1, 1]] }, 0.5) === 0.5 && evalShape({ points: [[0, 0], [0.5, 0], [0.5, 1], [1, 1]] }, 0.5) === 1, "evalShape");
console.assert(fmtDur({ num: 3, den: 16 }) === "1/8." && fmtDur({ num: 1, den: 12 }) === "1/8T" && fmtDur({ bars: 2 }) === "2 bars", "fmtDur");
