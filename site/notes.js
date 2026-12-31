// The owner's page: read what came in, and decide what goes on the wall. The password is only kept until this tab closes.
const $ = id => document.getElementById(id), ROOMS = { rain: 'Rainy Night', gold: 'Golden Hour', dusk: 'Lamplight' }
let key = sessionStorage.getItem('notes')
async function ask(body) {
  const r = await fetch('api/notes', { method: 'POST', headers: { 'Content-Type': 'application/json', Authorization: 'Bearer ' + key }, body: JSON.stringify(body) }), a = await r.json().catch(() => ({}))
  if (!r.ok) throw Object.assign(new Error(a.error ?? 'Something went wrong. Try again in a moment.'), { status: r.status }); return a
}
const make = (tag, text) => { const e = document.createElement(tag); e.textContent = text; return e }
function slip(note, acts) {
  const li = document.createElement('li'), by = [note.name, ROOMS[note.room]].filter(Boolean).join(', '), row = make('div', ''); row.className = 'do'; li.append(make('q', note.words)); if (by) li.append(make('cite', by))
  for (const [label, act] of acts) { const b = make('button', label); b.type = 'button'; b.onclick = async () => { for (const x of row.children) x.disabled = true; try { const a = await ask({ do: act, id: note.id }); await show(); if (a.slow) $('told').textContent = 'Saved. The website may take up to a day to show it.' } catch (e) { $('told').textContent = e.message; for (const x of row.children) x.disabled = false } }; row.append(b) }
  li.append(row); return li
}
async function show() {
  const { waiting, more, wall } = await ask({ do: 'list' }); $('told').textContent = ''; $('key').hidden = true; $('key').style.display = 'none'; $('all').hidden = false
  $('none').textContent = waiting.length ? more ? 'These are the oldest hundred. More will follow.' : '' : 'Nothing new.'; $('bare').textContent = wall.length ? '' : 'The wall is empty, so the website asks for the first note.'
  $('waiting').replaceChildren(...waiting.map(n => slip(n, [['Put it up', 'put'], ['Throw it away', 'throw']]))); $('wall').replaceChildren(...wall.map(n => slip(n, [['Take it down', 'take']])))
}
const enter = () => show().then(() => sessionStorage.setItem('notes', key)).catch(e => { if (e.status === 401) sessionStorage.removeItem('notes'); $('told').textContent = e.message })
$('key').onsubmit = e => { e.preventDefault(); key = e.target.querySelector('input').value; enter() }
if (key) enter()
