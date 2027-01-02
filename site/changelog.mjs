// Makes changelog.html from ../CHANGELOG.md, so the website and the repository always say the same. Run it after changing either: node changelog.mjs
import { readFileSync, writeFileSync } from 'node:fs'
import { fileURLToPath } from 'node:url'
const at = p => new URL(p, import.meta.url), safe = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;')
// Real apostrophes, and the few marks the file uses.
const words = s => safe(s).replace(/(\w)'(\w|\s|$)/g, '$1’$2').replace(/\*\*(.+?)\*\*/g, '<b>$1</b>').replace(/\[(.+?)\]\((https:\/\/[^)\s"]+)\)/g, '<a href="$2">$1</a>')

export function page(md) {
  const releases = md.split(/^## /m).slice(1).map(part => {
    const [head, ...lines] = part.trim().split('\n'), [name, date] = head.split(/, (?=\d)/), id = date ? 'v' + name : 'next'
    const title = lines.find(l => /^\*\*.+\*\*$/.test(l)).slice(2, -2), points = lines.filter(l => l.startsWith('- ')).map(l => l.slice(2))
    return `<section class="release${date ? '' : ' next'}" id="${id}">
  <p class="when"><a href="#${id}">${safe(name)}</a>${date ? `<time>${safe(date)}</time>` : ''}</p>
  <div><h2>${words(title)}</h2>
    <ul>${points.map(p => `<li>${words(p)}</li>`).join('\n      ')}</ul>${date ? `\n    <a class="files" href="https://github.com/neutrino225/spindle/releases/tag/v${name}">Download ${name}</a>` : ''}</div>
</section>`
  })
  return readFileSync(at('index.html'), 'utf8').match(/^[\s\S]*?<head>/)[0] + `
<!-- Made from CHANGELOG.md by changelog.mjs. Change it there. -->
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>What’s new in Spindle</title>
<meta name="description" content="Everything new in Spindle, the desktop turntable for Spotify and Apple Music, version by version, and what’s coming next.">
<meta name="theme-color" content="#0b0505">
<link rel="canonical" href="https://spindleapp.vercel.app/changelog">
<meta property="og:site_name" content="Spindle">
<meta property="og:url" content="https://spindleapp.vercel.app/changelog">
<meta property="og:title" content="What’s new in Spindle">
<meta property="og:description" content="Every version, and what’s coming next.">
<meta property="og:image" content="https://spindleapp.vercel.app/share.jpg">
<meta name="twitter:card" content="summary_large_image">
<link rel="icon" href="/favicon.ico" sizes="48x48">
<link rel="icon" href="/icon.svg" type="image/svg+xml">
<link rel="apple-touch-icon" href="/apple-touch-icon.png">
<link rel="stylesheet" href="/style.css">
<link rel="stylesheet" href="/changelog.css">
</head>
<body class="log">
<header class="nav"><a class="brand" href="/">${readFileSync(at('index.html'), 'utf8').match(/<a class="brand"[^>]*>(<svg[\s\S]*?<\/svg>)/)[1]}Spindle</a><a class="button small" href="/#get">Download</a></header>
<main class="wrap">
<h1>What’s new</h1>
${releases.join('\n')}
<p class="end">That’s where it began. To hear about new versions, <a href="https://github.com/neutrino225/spindle/releases">watch Spindle on GitHub</a>, or let Spindle tell you: it shows a dot on its icon.</p>
</main>
</body>
</html>
`
}
if (process.argv[1] === fileURLToPath(import.meta.url)) writeFileSync(at('changelog.html'), page(readFileSync(at('../CHANGELOG.md'), 'utf8')))
