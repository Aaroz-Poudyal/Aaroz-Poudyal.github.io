// Draws the "3D printed" pictures: a stack of layers whose width follows a profile.
let id = 0;
export const finishes = {
  tpu:  ['#0d1113', '#4b565b', '#20282b', '#0b0e10'],
  gold: ['#8a5a10', '#ffe9a0', '#d79a22', '#7a4b08'],
  petg: ['#a9c3c6', '#ffffff', '#d6e6e7', '#9db8bc'],
};

export function stack({ cx, top, bottom, layers, half, finish, sag = 0.14, opacity = 1 }) {
  const g = `g${++id}`, step = (bottom - top) / layers, max = Math.max(...Array.from({ length: layers }, (_, i) => half(i / (layers - 1))));
  const [a, b, c, d] = finishes[finish];
  let out = `<linearGradient id="${g}" gradientUnits="userSpaceOnUse" x1="${cx - max}" x2="${cx + max}" y1="0" y2="0"><stop stop-color="${a}"/><stop offset=".3" stop-color="${b}"/><stop offset=".6" stop-color="${c}"/><stop offset="1" stop-color="${d}"/></linearGradient><g opacity="${opacity}">`;
  // Bottom layer first, exactly as a printer would do it.
  for (let i = layers - 1; i >= 0; i--) {
    const w = half(i / (layers - 1)), y = top + i * step;
    if (w <= 0) continue;
    const s = w * sag, f = (n) => n.toFixed(1);
    out += `<path d="M${f(cx - w)} ${f(y)}a${f(w)} ${f(s)} 0 0 1 ${f(2 * w)} 0v${f(step)}a${f(w)} ${f(s)} 0 0 1 ${f(-2 * w)} 0z" fill="url(#${g})" stroke="#0a1b20" stroke-opacity=".32" stroke-width="1"/>`;
  }
  return out + '</g>';
}

const { sin, PI, sqrt, max } = Math;
const vase = (t) => 46 + 26 * sin(t * PI * 1.35 + 0.5) + 10 * t;
const lamp = (t) => (t < 0.72 ? 22 + 58 * sin((t / 0.72) * PI * 0.62) : t < 0.8 ? 26 : 26 + (t - 0.8) * 190);
const bumper = (t) => 70 + 9 * sin(t * PI * 9);

export const shelf = () => `<svg viewBox="0 0 560 330" role="img" aria-label="Drawing of three 3D prints: a gold vase, a foggy white lamp and a black flexible bumper"><path d="M0 290h560v40H0z" fill="#172c4a"/><g fill="#335b91"><ellipse cx="128" cy="292" rx="96" ry="13"/><ellipse cx="306" cy="292" rx="92" ry="13"/><ellipse cx="466" cy="292" rx="92" ry="13"/></g>${stack({ cx: 110, top: 40, bottom: 284, layers: 40, half: vase, finish: 'gold' })}<ellipse cx="110" cy="40" rx="${vase(0) - 6}" ry="7" fill="#5c3806"/>${stack({ cx: 288, top: 84, bottom: 284, layers: 34, half: lamp, finish: 'petg', opacity: 0.94 })}${stack({ cx: 450, top: 172, bottom: 282, layers: 18, half: bumper, finish: 'tpu' })}<ellipse cx="450" cy="172" rx="54" ry="8" fill="#050708"/></svg>`;

export const swatch = (finish) => `<svg viewBox="0 0 360 170" aria-hidden="true"><path d="M0 0h360v170H0z" fill="#1b2940"/>${stack({ cx: 180, top: 34, bottom: 230, layers: 24, half: () => 190, finish, sag: 0.1, opacity: finish === 'petg' ? 0.82 : 1 })}</svg>`;

// Head and shoulders, shown until the real photo is added.
export const bust = () => {
  const half = (t) => {
    if (t < 0.52) { const k = (t - 0.27) / 0.27; return max(0, 92 * sqrt(max(0, 1 - k * k))) * (t > 0.3 ? 0.98 : 1); }
    if (t < 0.64) return 44;
    const k = (t - 0.64) / 0.36;
    return 44 + 146 * sqrt(1 - (1 - k) ** 2);
  };
  const s = stack({ cx: 200, top: 34, bottom: 440, layers: 46, half, finish: 'petg', sag: 0.1 });
  return (cls, hidden) => `<svg class="${cls}" viewBox="0 0 400 432" preserveAspectRatio="xMidYMax slice" ${hidden ? 'aria-hidden="true"' : 'role="img" aria-label="Placeholder figure, to be replaced by a photo of Aaroz"'}>${hidden ? s.replaceAll('id="g', 'id="h').replaceAll('url(#g', 'url(#h') : s}</svg>`;
};
