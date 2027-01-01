import { read, write, same, tidy } from './record-link.js'
const $ = id => document.getElementById(id), body = document.body, form = $('write'), [note, name] = form.elements
const keep = { get: () => { try { return localStorage.getItem('name') ?? '' } catch { return '' } }, set: v => { try { localStorage.setItem('name', v) } catch {} } }
let record, look

function show() {
  const fragment = location.hash.slice(1), sending = fragment.startsWith('send&'), mode = !(record = read(sending ? fragment.slice(5) : fragment)) ? 'empty' : sending ? 'send' : 'open'
  body.dataset.mode = mode; document.querySelector('main').hidden = false; body.classList.toggle('touch', /Android|iPhone|iPad|Mobile/.test(navigator.userAgent) || (/Macintosh/.test(navigator.userAgent) && navigator.maxTouchPoints > 1))
  const h1 = document.querySelector('h1'); h1.textContent = mode === 'send' ? 'Send this record' : mode === 'empty' ? 'There’s nothing on this one' : record.b ? `${record.b} sent you a record` : 'Someone sent you a record'
  document.title = h1.textContent; if (mode === 'empty') return
  $('song').textContent = [record.t, record.a].filter(Boolean).join(' by '); cover()
  form.hidden = !sending; $('slip').hidden = sending || !record.n
  if (sending) { note.value = record.n ?? ''; name.value = record.b ?? keep.get(); size(); note.focus({ preventScroll: true }) }
  else {
    const by = document.createElement('i'); by.textContent = record.b ?? ''; $('slip').replaceChildren(record.n ?? '', by); $('slip').classList.toggle('long', [...record.n ?? ''].length > 48)
    const all = write(record); $('put').href = 'spindle://record?' + (all.length < 1900 ? all : write({ ...record, l: '', c: '' })); links()      // Windows opens no address that is much longer
  }
  look = record.c && record.m ? null : find(record)
}
const words = () => [record.t, record.a].filter(Boolean).join(' ')
function links() {
  const q = encodeURIComponent(words()); $('spotify').href = record.s ? 'https://open.spotify.com/track/' + record.s : 'https://open.spotify.com/search/' + q
  $('apple').href = record.m ? 'https://music.apple.com/us/song/' + record.m : 'https://music.apple.com/us/search?term=' + q
}
function cover() { const i = $('cover'); i.onload = () => { i.hidden = false }; i.onerror = () => { i.hidden = true }; if (record.c) { i.alt = `The cover of ${record.l || record.t}`; i.src = record.c } else i.hidden = true }
// Apple's public catalogue knows the cover, and where the song is on Apple Music. It is asked for the song only, never the note.
async function find(mine) {
  try {
    const r = await fetch('https://itunes.apple.com/search?media=music&entity=song&limit=15&term=' + encodeURIComponent(words()), { signal: AbortSignal.timeout(6000) }), all = (await r.json()).results.filter(x => same(mine, { t: x.trackName ?? '', a: x.artistName ?? '' }))
    const hit = all.find(x => tidy(x.collectionName ?? '', 200) === mine.l) ?? all[0]; if (!hit || mine !== record) return
    const found = read(write({ t: mine.t, m: String(hit.trackId), c: (hit.artworkUrl100 ?? '').replace('100x100bb', '600x600bb') })); mine.m ??= found.m; if (!mine.c && found.c) { mine.c = found.c; cover() }
    if (body.dataset.mode === 'open') links()
  } catch {}      // the page works without
}
function size() { form.classList.toggle('long', [...note.value].length > 48) }
note.oninput = size; name.oninput = () => keep.set(name.value)
note.onkeydown = e => { if (e.key === 'Enter') { e.preventDefault(); name.focus() } }; form.onsubmit = e => { e.preventDefault(); $('copy').click() }
$('copy').onclick = async () => {
  const b = $('copy'), said = $('copied'); b.disabled = true; await look; b.disabled = false
  const link = location.origin + location.pathname + '#' + write(read(write({ ...record, n: note.value, b: name.value })))
  try { await navigator.clipboard.writeText(link); b.textContent = 'Copied'; said.textContent = 'Now paste it to someone. The note is only in the link. We never see it or keep it.'; setTimeout(() => { b.textContent = 'Copy the link' }, 2500) }
  catch { said.textContent = 'Your browser didn’t let us copy it. Here it is: ' + link }
}
$('put').onclick = () => setTimeout(() => { $('hint').textContent = 'If music is playing, you’ll find it in Spindle’s menu, under Records for You.' }, 1200)
addEventListener('hashchange', show); show()
