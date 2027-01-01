// Builds the site into docs/. Run: node build.mjs   (needs Node 18+, nothing to install)
import { readFileSync, writeFileSync, readdirSync, rmSync, mkdirSync, cpSync, existsSync } from 'node:fs';
import { bust, shelf, swatch } from './src/art.mjs';

const at = (p) => new URL(p, import.meta.url);
const read = (p) => readFileSync(at(p), 'utf8');
const site = JSON.parse(read('site.config.json'));
const esc = (s) => String(s).replace(/[&<>"']/g, (c) => `&#${c.charCodeAt(0)};`);
const base = site.siteUrl.replace(/\/$/, '');
const live = base && !site.draft;

const channels = [
  ['Ve', 'Veritasium', 'Science and engineering', 'https://www.youtube.com/@veritasium', 'blue'],
  ['Mr', 'Mark Rober', 'Engineering builds', 'https://www.youtube.com/c/MarkRober/videos', 'orange'],
  ['Al', 'The Action Lab', 'Experiments', 'https://www.youtube.com/channel/UC1VLQPn9cYSqx8plbk9RxxQ/videos', 'orange'],
  ['Nr', 'NileRed', 'Chemistry', 'https://www.youtube.com/c/nilered', 'blue'],
  ['Ck', 'CNC Kitchen', '3D printing', 'https://www.youtube.com/@CNCKitchen', 'orange'],
  ['Mm', "Maker's Muse", '3D printing', 'https://www.youtube.com/@MakersMuse', 'blue'],
  ['Hi', 'Huge If True', 'Tech, by Cleo Abram', 'https://www.youtube.com/@CleoAbram', 'blue'],
  ['St', 'StarTalk', 'Space, with Neil deGrasse Tyson', 'https://www.youtube.com/startalk', 'orange'],
];
const materials = [
  ['tpu', 'Black TPU', 'Tough and bendable. Good for phone cases, drone mounts and protective bumpers.'],
  ['gold', 'Gold silk PLA', 'A glossy, metallic shine. Good for display models, logos and decor.'],
  ['petg', 'Foggy white PETG', 'Strong and temperature resistant, with a semi-translucent look.'],
];

rmSync(at('docs'), { recursive: true, force: true });
mkdirSync(at('docs/codes'), { recursive: true });
for (const f of ['style.css', 'site.js', 'fonts', 'img']) cpSync(at(`src/${f}`), at(`docs/${f}`), { recursive: true });

// Hero photo: uses src/img/<photo>.jpg, .jpeg, .png or .webp when it exists.
const photo = readdirSync(at('src/img')).find((f) => /\.(jpe?g|png|webp)$/i.test(f) && f.replace(/\.\w+$/, '') === site.photo);
const hero = (root) => {
  const draw = bust();
  const pic = photo
    ? `<img class="ghost" src="${root}img/${photo}" alt=""><img class="print" src="${root}img/${photo}" alt="${esc(site.photoAlt)}" fetchpriority="high">`
    : draw('ghost', true) + draw('print', false) + '<span class="note">Photo of Aaroz goes here</span>';
  return `<div class="stage">${pic}<div class="gantry"><div class="rail"></div><svg class="nozzle" viewBox="0 0 52 56" aria-hidden="true"><path d="M4 0h44v30H4z" fill="#cbd5e1"/><path d="M4 0h12v30H4z" fill="#f8fafc"/><path d="M14 30h24l-8 16h-8z" fill="#fb923c"/><path d="M22 46h8v4h-8z" fill="#fed7aa"/></svg></div></div><div class="bed"></div>`;
};

const projects = readdirSync(at('src/codes'), { withFileTypes: true }).filter((d) => d.isDirectory())
  .map((d) => ({ slug: d.name, ...JSON.parse(read(`src/codes/${d.name}/project.json`)),
    files: existsSync(at(`src/codes/${d.name}/files`)) ? readdirSync(at(`src/codes/${d.name}/files`)).filter((f) => f !== 'README.txt' && !f.startsWith('.')) : [] }))
  .sort((a, b) => a.order - b.order);

const codeList = (root) => `<ul class="projects">${projects.map((p) => `<li><a href="${root}codes/${p.slug}.html"><svg viewBox="0 0 56 56" aria-hidden="true"><rect width="56" height="56" rx="16" fill="#1d3b66"/><path d="M22 18 12 28l10 10M34 18l10 10-10 10" fill="none" stroke="#fb923c" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"/></svg><div><h3>${esc(p.title)}</h3><p>${esc(p.summary)}${p.files.length ? '' : ' Code coming soon.'}</p></div><span class="btn tonal go">Open</span></a></li>`).join('')}</ul>`;

const mail = `mailto:${site.email}`;
const parts = (root) => ({
  root, hero: hero(root), shelf: shelf(), codeList: codeList(root),
  channels: channels.map(([s, n, d, u, c]) => `<li class="${c}"><a href="${u}" rel="noopener"><b aria-hidden="true">${s}</b><strong>${n}</strong><span>${d}</span></a></li>`).join(''),
  materials: materials.map(([f, n, d]) => `<div>${swatch(f)}<div class="in"><h3>${n}</h3><p>${d}</p></div></div>`).join(''),
  email: `<p class="mail"><a id="email" href="${mail}">${site.email}</a><button class="btn tonal" type="button" data-copy="email">Copy address</button></p>`,
  printMail: `${mail}?subject=${encodeURIComponent('3D print request')}&amp;body=${encodeURIComponent('What I need printed:\nRough size:\nMaterial (TPU, silk PLA, PETG or not sure):\n')}`,
  youtube: site.youtube,
  launch: site.launchNote ? `<p>${esc(site.launchNote)}</p>` : '',
});
const fill = (html, root) => { const p = parts(root); return html.replace(/\{\{(\w+)\}\}/g, (m, k) => { if (!(k in p)) throw new Error(`Unknown placeholder ${m}`); return p[k]; }); };

const pages = readdirSync(at('src/pages')).filter((f) => f.endsWith('.html')).map((f) => {
  const [, meta, body] = read(`src/pages/${f}`).match(/^<!--([\s\S]*?)-->([\s\S]*)$/);
  return { path: f, ...JSON.parse(meta), body };
}).sort((a, b) => a.order - b.order);

function schema(page, url) {
  const person = { '@type': 'Person', name: site.name };
  if (page.schema === 'business') return { '@context': 'https://schema.org', '@type': 'LocalBusiness', name: 'The New Layer 3-D', description: page.description, email: site.email, founder: person, areaServed: 'Wollongong NSW', address: { '@type': 'PostalAddress', addressLocality: 'Wollongong', addressRegion: 'NSW', addressCountry: 'AU' }, ...(url && { url }) };
  if (page.path === 'index.html') return { '@context': 'https://schema.org', '@type': 'WebSite', name: site.name, author: person, ...(url && { url }) };
}

function layout(page, root, body) {
  const url = base && `${base}/${page.path === 'index.html' ? '' : page.path}`;
  const data = schema(page, url);
  const links = pages.filter((p) => p.nav).map((p) => `<a href="${root}${p.path}"${p.path === (page.parent ?? page.path) ? ' aria-current="page"' : ''}>${esc(p.nav)}</a>`).join('');
  return `<!DOCTYPE html>
<html lang="en-AU">
<head>
<meta charset="utf-8">
<title>${esc(page.title)}</title>
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="description" content="${esc(page.description)}">
${live && !page.noindex ? '' : '<meta name="robots" content="noindex">\n'}${url ? `<link rel="canonical" href="${url}">\n<meta property="og:url" content="${url}">\n` : ''}<meta property="og:type" content="website">
<meta property="og:locale" content="en_AU">
<meta property="og:title" content="${esc(page.title)}">
<meta property="og:description" content="${esc(page.description)}">
${url && photo ? `<meta property="og:image" content="${base}/img/${photo}">\n` : ''}<meta name="theme-color" content="#263449">
<link rel="icon" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 32 32'%3E%3Crect width='32' height='32' rx='8' fill='%232563eb'/%3E%3Cpath d='M7 22h18M9 16h14M12 10h8' stroke='%23fb923c' stroke-width='4' stroke-linecap='round'/%3E%3C/svg%3E">
<link rel="preload" href="${root}fonts/roboto-flex.woff2" as="font" type="font/woff2" crossorigin>
<link rel="stylesheet" href="${root}style.css">
${data ? `<script type="application/ld+json">${JSON.stringify(data).replace(/</g, '\\u003c')}</script>\n` : ''}</head>
<body>
<a class="skip" href="#main">Skip to content</a>
<header class="bar"><a href="${root}index.html">${esc(site.name)}</a><nav aria-label="Main">${links}</nav></header>
<main id="main">${body}</main>
<footer><span>${esc(site.name)}, Wollongong NSW</span><span>${links.replace(/ aria-current="page"/g, '')}</span></footer>
<script src="${root}site.js" defer></script>
</body>
</html>
`;
}

for (const p of pages) writeFileSync(at(`docs/${p.path}`), layout(p, '', fill(p.body, '')));

for (const p of projects) {
  const code = p.files.map((f, i) => `<div class="codebar"><span>${esc(f)}</span><button class="btn tonal" type="button" data-copy="code${i}">Copy code</button></div><pre tabindex="0"><code id="code${i}">${esc(read(`src/codes/${p.slug}/files/${f}`))}</code></pre>`).join('')
    || '<div class="empty"><h2>The code is coming soon</h2><p>Watch the video in the meantime, then check back here.</p></div>';
  const page = { path: `codes/${p.slug}.html`, parent: 'codes.html', title: `${p.title} | ${site.name}`, description: p.summary, noindex: !p.files.length };
  writeFileSync(at(`docs/${page.path}`), layout(page, '../', `<section class="band top"><p><a href="../codes.html">Back to all code</a></p><h1>${esc(p.title)}</h1><p class="lead">${esc(p.summary)}</p>${p.video ? `<p class="actions"><a class="btn" href="${esc(p.video)}" rel="noopener">Watch on YouTube</a></p>` : ''}${code}${p.credit ? `<p class="credit">${esc(p.credit.text)} <a href="${esc(p.credit.url)}" rel="noopener">Watch the original</a></p>` : ''}</section>`));
}

writeFileSync(at('docs/.nojekyll'), ''); // tells GitHub Pages to serve the files as they are

if (live) {
  const urls = [...pages.map((p) => (p.path === 'index.html' ? '' : p.path)), ...projects.filter((p) => p.files.length).map((p) => `codes/${p.slug}.html`)];
  writeFileSync(at('docs/sitemap.xml'), `<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">${urls.map((u) => `<url><loc>${base}/${u}</loc></url>`).join('')}</urlset>\n`);
  writeFileSync(at('docs/robots.txt'), `User-agent: *\nAllow: /\nSitemap: ${base}/sitemap.xml\n`);
}
console.log(`Built ${pages.length} pages and ${projects.length} code project(s).`);
if (!photo) console.log(`Photo missing: add src/img/${site.photo}.jpg`);
if (!live) console.log('Draft: search engines are told not to index it. Set siteUrl and draft:false in site.config.json to go live.');
