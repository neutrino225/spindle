// The Chip in section stays hidden until DONATE has a link.
const DONATE = ''

const SCENES = { rain: 'Rainy Night', gold: 'Golden Hour', dusk: 'Lamplight' }          // the first one is shown first
const RECORDS = [['Harlem', 'Bill Withers', 'Just As I Am'], ['Desolation Row', 'Bob Dylan', 'Highway 61 Revisited'], ['You Shook Me', 'Led Zeppelin', 'Led Zeppelin'], ['Caroline, No', 'The Beach Boys', 'Pet Sounds']]
const $ = id => document.getElementById(id), calm = matchMedia('(prefers-reduced-motion: reduce)'), narrow = matchMedia('(max-width: 760px)')
const view = $('view'), chapters = [...document.querySelectorAll('[data-chapter]')]
let resting = false, covered = false, tired, scene = 'rain', info, record = 0, playing = false, away = false, frame = 6, timer, turn, at = -1, pos = 0, goal = 0, running = false

// The install steps are an open record sleeve: side A is Mac, side B is Windows, and one track at a time shows its picture.
const sleeve = document.querySelector('.sleeve'), turnTo = side => {
  sleeve.querySelector(`[value=${side}]`).checked = true; for (const ol of sleeve.querySelectorAll('ol')) ol.hidden = ol.dataset.side !== side
}
{
  const cue = li => { for (const x of li.parentElement.children) x.firstElementChild.removeAttribute('aria-current'); li.firstElementChild.setAttribute('aria-current', 'step') }
  for (const ol of sleeve.querySelectorAll('ol')) cue(ol.firstElementChild)
  sleeve.onclick = e => { const li = e.target.closest('li'); if (li) cue(li) }
  sleeve.onchange = e => turnTo(e.target.value)
}

// The download button is for the visitor's own computer. The menu beside it has both, in case the guess is wrong.
{
  const pick = $('pick'), main = pick.querySelector('a'), menu = pick.querySelector('details'), close = () => { menu.open = false }
  const use = a => { turnTo(a.dataset.system); main.href = a.href; main.replaceChildren(a.dataset.system === 'mac' ? 'Download for Mac' : 'Download for Windows', a.querySelector('svg').cloneNode(true)) }
  use(pick.querySelector(`[data-system=${/Windows/.test(navigator.userAgent) ? 'windows' : 'mac'}]`))
  pick.addEventListener('click', e => { if (e.target.closest('a')) setTimeout(() => $('opening').scrollIntoView({ behavior: calm.matches ? 'auto' : 'smooth' }), 600) })     // the file is on its way, so show what's next
  menu.addEventListener('click', e => { const a = e.target.closest('a'); if (a) { use(a); close() } })
  menu.addEventListener('keydown', e => { if (e.key === 'Escape' && menu.open) { close(); menu.querySelector('summary').focus() } })
  menu.addEventListener('focusout', e => { if (e.relatedTarget && !menu.contains(e.relatedTarget)) close() })
  document.addEventListener('pointerdown', e => { if (!menu.contains(e.target)) close() })
}
if (DONATE) { $('donate').hidden = false; document.querySelector('[data-donate]').href = DONATE }

// The wall of notes ends with a blank one to write on. While it's empty, that note asks for the first. Notes are approved on notes.html.
{
  const wall = $('notes').querySelector('ul'), sheet = $('sheet'), form = sheet.querySelector('form'), words = form.elements.words, said = $('said'), send = form.querySelector('button')
  const stick = (text, foot) => { const slip = document.createElement('li'), q = document.createElement('q'); q.textContent = text; slip.append(q); if (foot) slip.append(foot); wall.append(slip) }
  const open = () => { sheet.classList.remove('sent'); said.textContent = ''; sheet.showModal(); words.focus() }
  fetch('api/notes').then(r => r.ok ? r.json() : Promise.reject()).then(notes => {                // if it can't be read, there's no wall
    const first = !notes.length; if (first) { $('notes').classList.add('first'); $('notes').querySelector('h2').textContent = 'This wall needs a note.' }
    for (const { words, name, room } of notes) { const by = [name, SCENES[room]].filter(Boolean).join(', '), cite = document.createElement('cite'); cite.textContent = by; stick(words, by && cite) }
    const b = document.createElement('button'); b.type = 'button'; b.textContent = first ? 'Write the first one' : 'Add yours'; b.onclick = open; stick(first ? 'Nobody’s written on this one yet. Want to be the first?' : 'This one’s blank. What would you write?', b); $('notes').hidden = false
  }).catch(() => { document.querySelector('.nav [href="#notes"]').hidden = true })
  words.oninput = () => { words.style.height = 'auto'; words.style.height = words.scrollHeight + 'px'; $('left').textContent = words.value.length > 120 ? 160 - words.value.length + ' left' : '' }
  $('shut').onclick = () => sheet.close(); sheet.onclick = e => { if (e.target === sheet && !words.value) sheet.close() }
  form.onsubmit = async e => {
    e.preventDefault(); const v = form.elements; send.disabled = true; said.textContent = ''
    try {
      const r = await fetch('api/notes', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ words: words.value, name: v.name.value, room: v.room.value, show: v.show.checked, website: v.website.value }) }), a = await r.json().catch(() => ({}))
      if (r.ok) { form.reset(); words.oninput(); sheet.classList.add('sent'); said.textContent = 'Got it, thank you! We’ll read it before it goes on the wall.'; $('shut').focus() } else said.textContent = a.error ?? 'Something went wrong. Try again in a moment.'
    } catch { said.textContent = 'That didn’t go through. Check your connection and try again.' }
    send.disabled = false
  }
}

// The camera. Each stop is a scale and the point of the 1920 by 1248 scene that sits at a given place on screen.
function stops() {
  const w = view.clientWidth, h = view.clientHeight, stop = (k, x, y, sx, sy) => ({ k, x: sx - x * k, y: sy - y * k })
  if (narrow.matches) {
    const k = w / 1260, wide = stop(k, 1085, 1040, w / 2, h - 235), glass = Math.max(w / 800, h * .31 / 520)
    return [wide, stop(Math.max(w / 1160, h * .52 / 1248), 1060, 1040, w / 2, h * .5), stop(w / 560, 900, 810, w / 2, h * .33), stop(w / 620, 1397, 704, w / 2, h * .31), stop(w / 660, 906, 1000, w / 2, h * .4), stop(w / 330, 1065, 990, w / 2, h * .4), stop(glass, 780, 285, w / 2, Math.min(h * .31, 285 * glass)), stop(w / 480, 830, 838, w / 2, h * .31), stop(w / 560, 830, 838, w / 2, h * .31), stop(Math.max(w / 1160, h * .52 / 1248), 1060, 1040, w / 2, h * .5)]
  }
  const k = Math.min(Math.max(w / 1920, h / 1248), h * .54 / 542), wide = { k, x: (w - 1920 * k) / 2, y: Math.max(h - 1248 * k, Math.min(0, h - 130 - 1040 * k)) }
  const glass = Math.max(w / 1500, h / 860)     // the words are near the top of the picture, so never show what's above it
  return [wide, wide, stop(Math.max(w / 960, h / 600), 920, 820, w * .36, h * .5), stop(Math.max(w / 1150, h / 720), 1397, 704, w * .695, h * .5), stop(Math.max(w / 830, h / 560), 906, 1000, w / 2, h * .4), stop(Math.max(w / 560, h / 380), 1020, 985, w / 2, h * .36), stop(glass, 780, 285, w * .31, Math.min(h * .5, 285 * glass)), stop(Math.max(w / 800, h / 500), 830, 838, w * .33, h * .52), stop(Math.max(w / 1020, h / 640), 830, 838, w * .32, h * .52), wide]
}
const mix = (a, b, t) => a + (b - a) * t, ease = t => t * t * t * (t * (6 * t - 15) + 10)
function camera() {                            // hold at each stop, travel between them
  const s = stops(), w = view.clientWidth, h = view.clientHeight, i = Math.min(8, Math.floor(pos)), t = ease(Math.max(0, Math.min(1, (pos - i - .22) / .56)))
  const a = s[i], b = s[i + 1], k = a.k * (b.k / a.k) ** t, u = Math.abs(b.k - a.k) < 1e-4 ? t : (k - a.k) / (b.k - a.k)
  $('stage').style.transform = `translate(${mix(a.x, b.x, u)}px,${mix(a.y, b.y, u)}px) scale(${k})`
  const far = n => n === 1 || n === 9 ? 1 : 0, m = mix(far(i), far(i + 1), t), lens = $('lens').style       // how far the view has pulled back to show the Mac
  if (narrow.matches) { lens.transform = `translateY(${72 * m}px) scale(${1 - .1 * m})`; lens.transformOrigin = '50% 0'; lens.clipPath = m ? `inset(0 0 ${44 * m}% 0 round ${22 * m}px)` : ''; lens.boxShadow = '' }
  else { lens.transform = `translate(${w * .165 * m}px,${h * .02 * m}px) scale(${1 - .42 * m})`; lens.transformOrigin = ''; lens.clipPath = ''; lens.borderRadius = 26 * m + 'px'; lens.boxShadow = m ? '0 0 0 18px #0b0505,0 0 0 20.5px #7f372b,0 4rem 7rem 1rem #0b0505' : '' }
  chapter(Math.round(pos))
}
function chapter(n) {
  if (n === at) return
  const from = at; at = n; view.dataset.at = n
  for (const c of chapters) c.classList.toggle('on', +c.dataset.chapter === n)
  if (n === 2 && from >= 0 && !calm.matches) { setPlaying(false); setTimeout(() => at === 2 && setPlaying(true), 1000) }       // show the needle going down
  else if (from >= 0 && !playing && n !== 2) setPlaying(true)
  if (n === 1 || n === 9) settle(n); ten(); cover(); sing(); if ((n === 5) !== (from === 5) && info) title(); dance()
}
// Lyrics on the window: pictures of the app's own writing, each laid over the last
const lines = [0, 1, 2].map(() => Object.assign(new Image(), { alt: '' })); let line = 0, singing
function sing() {
  if (at >= 3 && !lines[0].src) lines.forEach((l, n) => { l.src = `img/rain/lyric${n}.webp` })
  clearInterval(singing); if (at !== 6 || away || document.hidden) return
  if (!$('glass').firstChild) $('glass').append(lines[0])
  if (!calm.matches) singing = setInterval(async () => {
    const l = lines[(line + 1) % 3]; await l.decode().catch(() => {}); line = lines.indexOf(l); $('glass').append(l); l.animate([{ opacity: 0 }, { opacity: 1 }], 500)
  }, 2800)
}
function step() {                              // follow the scroll with a little weight, and stop when settled
  pos += (goal - pos) * .14; if (Math.abs(goal - pos) < .0008) { pos = goal; running = false } else requestAnimationFrame(step)
  camera()
}
function scrolled() {
  const r = $('story').getBoundingClientRect(); view.classList.toggle('left-behind', r.bottom < innerHeight * .9); goal = Math.max(0, Math.min(1, -r.top / (r.height - innerHeight))) * 9
  if (calm.matches) { pos = Math.round(goal); return camera() }
  if (!running && goal !== pos) { running = true; requestAnimationFrame(step) }
}
// CSS matrix that lays a w by h box onto four corners
function onto(w, h, [a, b, c, d]) {
  const sx = a[0] - b[0] + c[0] - d[0], sy = a[1] - b[1] + c[1] - d[1], x1 = b[0] - c[0], x2 = d[0] - c[0], y1 = b[1] - c[1], y2 = d[1] - c[1], n = x1 * y2 - x2 * y1
  const g = (sx * y2 - x2 * sy) / n, i = (x1 * sy - sx * y1) / n
  return `matrix3d(${[(b[0] - a[0] + g * b[0]) / w, (b[1] - a[1] + g * b[1]) / w, 0, g / w, (d[0] - a[0] + i * d[0]) / h, (d[1] - a[1] + i * d[1]) / h, 0, i / h, 0, 0, 1, 0, a[0], a[1], 0, 1].join()})`
}
const place = (el, [x, y, w, h]) => Object.assign(el.style, { left: x + 'px', top: y + 'px', width: w + 'px', height: h + 'px' })

function show(text) {                          // the same 178 by 13 dots as the app
  const small = document.createElement('canvas'); small.width = 178; small.height = 13
  const s = small.getContext('2d', { willReadFrequently: true }); s.font = '9px Monaco, monospace'; s.fillStyle = '#fff'
  text = text.toUpperCase().slice(0, 29); for (let i = 0; i < text.length; i++) s.fillText(text[i], 5 + i * 6 - Math.max(0, text.length * 6 - 172), 10)
  const on = s.getImageData(0, 0, 178, 13).data, c = $('display').getContext('2d'); c.clearRect(0, 0, 1424, 104)
  for (let y = 0; y < 13; y++) for (let x = 0; x < 178; x++) dot(c, x, y, on[(y * 178 + x) * 4 + 3] > 110)
}
const dot = (c, x, y, on) => { c.fillStyle = on ? info.lit : info.dim; c.fillRect(x * 8 + .6, y * 8 + .6, 6.8, 6.8) }
function title() {                             // beside the bars there is room for 23 letters, and the artist is cut short first
  const [song, artist] = RECORDS[record], room = 20 - song.length
  show(at !== 5 || artist.length <= room ? `${song} - ${artist}` : room < 5 ? song : `${song} - ${artist.slice(0, room - 1).trim()}…`); if (at === 5) bars()
}
// The visualizer: ten bars that jump up and sink, each with a dot that falls more slowly, as in the app. A page hears no music, so they follow a beat of their own.
const heights = Array(10).fill(0), peaks = Array(10).fill(0); let dancing, beat = 0
function bars() {
  const c = $('display').getContext('2d'); c.clearRect(145 * 8, 0, 30 * 8, 104)
  for (let b = 0; b < 10; b++) for (let x = 0; x < 3; x++) for (let y = 0; y < 13; y++) dot(c, 145 + b * 3 + x, y, x < 2 && (11 - y >= 0 && 11 - y < Math.round(heights[b] * 9) || peaks[b] > .05 && 11 - y === Math.round(peaks[b] * 10)))
}
function dance() {
  clearInterval(dancing); if (at !== 5 || !info) return
  if (calm.matches) { [.9, .7, .55, .62, .4, .5, .72, .38, .3, .2].forEach((v, b) => { heights[b] = v; peaks[b] = Math.min(1, v + .15) }); return bars() }
  if (away || document.hidden) return
  dancing = setInterval(() => {
    const dt = 1 / 16; if (playing) beat += dt * 1.75                                       // 105 beats a minute
    const since = (every, late = 0) => (beat + every - late) % every, hit = (t, how) => Math.exp(-t * how)
    for (let b = 0; b < 10; b++) {
      const kick = hit(since(2), 3) + .7 * hit(since(4, 2.5), 3), snare = hit(since(2, 1), 4), hat = hit(since(.5), 5), tune = .5 + .5 * Math.sin(Math.floor(beat * 2) * 2.4 + b * 1.7)
      const v = playing ? Math.min(1, kick * Math.max(0, 1 - b / 3.2) + snare * Math.max(0, .8 - Math.abs(b - 5) / 5) + hat * Math.max(0, (b - 5) / 7) + tune * (b > 1 && b < 8 ? .75 : .3)) : 0
      heights[b] = v > heights[b] ? heights[b] + (v - heights[b]) * .8 : Math.max(v, heights[b] - 1.95 * dt); peaks[b] = Math.max(heights[b], peaks[b] - .675 * dt)
    }
    bars()
  }, 1000 / 16)
}
const ready = {}                               // pictures already fetched and decoded
const fetchRecord = (id, n) => ready[id + n] ??= Promise.all(['cover', 'label'].map(k => { const i = new Image(); i.src = `img/${id}/${k}${n}.webp`; return i.decode().then(() => i, () => i) }))
async function draw() {                        // the old record stays up until the new one is ready to show
  const id = scene, n = record, at = `img/${id}/`; await fetchRecord(id, n); if (id !== scene || n !== record) return
  $('now').style.backgroundImage = `url(${at}cover${n}.webp)`; $('label').style.backgroundImage = `url(${at}label${n}.webp)`; title()
  fetchRecord(id, (n + 1) % RECORDS.length)
}
function lift() { $('arm').style.backgroundPosition = `0 ${frame / 6 * 100}%` }
function swing() {
  clearInterval(timer); const to = playing ? 0 : 6; if (calm.matches) { frame = to; return lift() }
  timer = setInterval(() => { if (frame === to) return clearInterval(timer); frame += Math.sign(to - frame); lift() }, 130)
}
function spin() {                              // turns only while it is playing and can be seen
  if (!turn) { turn = $('label').animate([{ transform: 'rotate(0)' }, { transform: 'rotate(360deg)' }], { duration: 1800, iterations: Infinity }); turn.pause() }
  playing && !resting && !covered && !away && !calm.matches && !document.hidden ? turn.play() : turn.pause()
}
function setPlaying(on) { playing = on; $('play').textContent = on ? 'Lift the needle' : 'Drop the needle'; swing(); spin() }
async function load(id) {
  const next = await (await fetch(`img/${id}/scene.json`)).json(); scene = id; info = next
  $('arm').style.backgroundImage = `url(img/${id}/arm.webp)`; place($('now'), info.now); place($('arm'), info.arm); place($('shade'), info.shade)
  $('plane').style.transform = onto(512, 512, info.label); $('display').style.transform = onto(1424, 104, info.display); lift(); draw()
}
function pick(box, name, value, text, change) {
  const l = document.createElement('label'), i = Object.assign(document.createElement('input'), { type: 'radio', name, value, onchange: change }); l.append(i, text); box.append(l); return i
}
RECORDS.forEach(([, artist, album], n) => { pick($('crate'), 'record', n, Object.assign(new Image(), { src: `img/art${n}.webp`, width: 320, height: 320, alt: `${album} by ${artist}` }), () => { record = n; draw(); setPlaying(true) }).checked = !n })
const walls = {}; let shown, above = 0
for (const [id, name] of Object.entries(SCENES)) {
  const img = Object.assign(new Image(), { alt: `Spindle, a desktop turntable, in the ${name} room`, width: 2560, height: 1664, decoding: 'async' }), box = document.createElement('div'), pic = document.createElement('picture')
  const from = (type, media, file) => Object.assign(document.createElement('source'), { type, media, srcset: `img/${id}/${file}` }), slim = '(max-width: 760px) and (max-aspect-ratio: 9/10)'
  img.style.backgroundImage = `url(img/${id}/room-tiny.webp)`; box.append(pic); $('walls').append(box)       // a blur of the room, until the real one is here
  walls[id] = { box, pic, ready: () => { if (!img.src) { pic.append(from('image/avif', slim, 'room-small.avif'), from('image/webp', slim, 'room-small.webp'), from('image/avif', '', 'room.avif'), img); img.src = `img/${id}/room.webp` } return img.decode().catch(() => {}) } }
  pic.append(img)
  pick($('picker'), 'room', id, name, () => wall(id))
}
async function wall(id) {                      // the new room slides open over the old one, from the side it was picked on
  if (id === shown) return
  const order = Object.keys(SCENES), side = shown && order.indexOf(id) < order.indexOf(shown) ? -1 : 1, first = !shown, { box, pic, ready } = walls[id]; shown = id
  for (const [k, w] of Object.entries(walls)) w.box.ariaHidden = k !== id
  if (!first) await Promise.race([ready(), new Promise(r => setTimeout(r, 120))])       // never wait long: the blur can go first
  if (id !== shown) return
  box.style.zIndex = ++above; if (first || calm.matches) return
  const how = { duration: 650, easing: 'cubic-bezier(.22,1,.36,1)' }
  box.animate([{ transform: `translateX(${side * 100}%)` }, { transform: 'none' }], how); pic.animate([{ transform: `translateX(${side * -100}%)` }, { transform: 'none' }], how)
}
const room = id => { document.querySelector(`[name=room][value=${id}]`).checked = true; wall(id) }
room('rain')
const every = () => { for (const w of Object.values(walls)) w.ready() }       // fetch the rooms once the top of the page is done
document.readyState === 'complete' ? every() : addEventListener('load', every)
let from                                       // on a phone, swipe to the next room
$('rooms').addEventListener('touchstart', e => { from = e.touches.length === 1 ? [e.touches[0].clientX, e.touches[0].clientY] : null }, { passive: true })
$('rooms').addEventListener('touchend', e => {
  if (!from) return
  const x = e.changedTouches[0].clientX - from[0], y = e.changedTouches[0].clientY - from[1], order = Object.keys(SCENES), next = order[order.indexOf(shown) - Math.sign(x)]
  from = null; if (Math.abs(x) > 45 && Math.abs(x) > Math.abs(y) * 1.5 && next) room(next)
}, { passive: true })

// the example window can be moved around, by pointer or arrow keys
const note = $('note'); let hold
const zoom = () => $('lens').getBoundingClientRect().width / $('lens').offsetWidth
function settle(n) {                          // where the window comes to rest: anywhere, or right over the record
  note.style.left = note.style.top = ''; if (n !== 9) return
  const s = stops()[9]; move(s.x + 830 * s.k - note.offsetWidth / 2, s.y + 848 * s.k - note.offsetHeight / 2)
}
function cover() {                             // the record waits while the window is over it
  const n = note.getBoundingClientRect(), l = $('label').getBoundingClientRect(), x = l.x + l.width / 2, y = l.y + l.height / 2
  covered = at === 9 && x > n.left && x < n.right && y > n.top && y < n.bottom; spin()
}
note.ontransitionend = cover
function move(x, y) { const d = $('desk'); note.style.left = Math.max(0, Math.min(x, d.clientWidth - note.offsetWidth)) + 'px'; note.style.top = Math.max(30, Math.min(y, d.clientHeight - note.offsetHeight)) + 'px'; cover() }
note.onpointerdown = e => { const z = zoom(); hold = [e.clientX / z - note.offsetLeft, e.clientY / z - note.offsetTop, z]; note.setPointerCapture(e.pointerId) }
note.onpointermove = e => { if (hold) move(e.clientX / hold[2] - hold[0], e.clientY / hold[2] - hold[1]) }
note.onpointerup = note.onpointercancel = () => { hold = null }
note.onkeydown = e => { const d = { ArrowLeft: [-30, 0], ArrowRight: [30, 0], ArrowUp: [0, -30], ArrowDown: [0, 30] }[e.key]; if (d) { e.preventDefault(); move(note.offsetLeft + d[0], note.offsetTop + d[1]) } }

// on battery: ten seconds of spinning, counted by a ring round the record, then a rest
function ten() {
  clearTimeout(tired); resting = false; $('ring').classList.remove('go'); void $('ring').getBoundingClientRect()
  if (at === 8) { $('ring').classList.add('go'); tired = setTimeout(() => { resting = true; spin() }, 10000) }
  spin()
}
$('again').onclick = () => { setPlaying(true); ten() }

$('play').onclick = () => setPlaying(!playing)
addEventListener('scroll', scrolled, { passive: true }); new ResizeObserver(() => { scrolled(); camera() }).observe(view); document.addEventListener('visibilitychange', () => { spin(); sing(); dance() })
new IntersectionObserver(([e]) => { away = !e.isIntersecting; spin(); sing(); dance() }).observe(view)
scrolled(); pos = goal; camera(); load('rain').then(() => setTimeout(() => playing || at === 2 || setPlaying(true), 1100))
