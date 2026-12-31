import test from 'node:test'
import assert from 'node:assert/strict'
import { notes, limiter } from '../api/_notes.js'

const PASS = 'only-for-these-tests'
function setup(o = {}) {
  const files = new Map(); let n = 0, purged = 0, t = 1767225600000
  const store = {
    read: async p => files.has(p) ? structuredClone(files.get(p)) : null,
    write: async (p, value, tag) => { const old = files.get(p); if ((tag ?? null) !== (old?.tag ?? null)) throw Object.assign(new Error(), { name: 'BlobPreconditionFailedError' }); files.set(p, { value: structuredClone(value), tag: 't' + ++n }) },
    list: async (p, m) => { const k = [...files.keys()].filter(x => x.startsWith(p)).sort(); return { ids: k.slice(0, m), more: k.length > m } },
    remove: async p => { files.delete(p) },
  }
  const api = notes({ store, password: PASS, purge: async () => { purged++ }, now: () => t, ...o })
  const post = async (b, h = {}, raw) => { const r = await api.POST(new Request('https://spindle.test/api/notes', { method: 'POST', headers: { 'content-type': 'application/json', origin: 'https://spindle.test', 'x-real-ip': '1', ...h }, body: raw ?? JSON.stringify(b) })); return { status: r.status, cache: r.headers.get('cache-control'), ...await r.json() } }
  return { files, store, api, post, boss: (b, h) => post(b, { authorization: 'Bearer ' + PASS, ...h }), wall: async () => (await api.GET()).json(), purged: () => purged, later: ms => { t += ms } }
}
const good = { words: 'Lovely.', name: 'Sam', room: 'rain', show: true }

test('an empty wall is an empty list', async () => { const s = setup(), r = await s.api.GET(); assert.deepEqual(await r.json(), []); assert.equal(r.headers.get('vercel-cache-tag'), 'notes') })
test('a note waits until it is approved, then shows without its id', async () => {
  const s = setup(); assert.equal((await s.post(good)).status, 200); assert.deepEqual(await s.wall(), [])
  const l = await s.boss({ do: 'list' }); assert.equal(l.waiting.length, 1); assert.equal(l.cache, 'no-store')
  assert.equal((await s.boss({ do: 'put', id: l.waiting[0].id })).ok, true); assert.deepEqual(await s.wall(), [{ words: 'Lovely.', name: 'Sam', room: 'rain' }]); assert.equal(s.purged(), 1)
  const m = await s.boss({ do: 'list' }); assert.equal(m.waiting.length, 0); assert.equal(m.wall.length, 1)
  await s.boss({ do: 'take', id: m.wall[0].id }); assert.deepEqual(await s.wall(), []); assert.equal(s.purged(), 2)
})
test('throwing a note away removes it', async () => { const s = setup(); await s.post(good); const { waiting: [n] } = await s.boss({ do: 'list' }); await s.boss({ do: 'throw', id: n.id }); assert.equal(s.files.size, 0) })
test('refuses what is missing, too long or not allowed to be shown', async () => {
  const s = setup(); for (const b of [{ ...good, words: ' \n ' }, { ...good, words: undefined }, { ...good, words: { a: 1 } }, { ...good, words: 'a'.repeat(161) }, { ...good, name: 'a'.repeat(41) }, { ...good, show: false }, { ...good, show: 'true' }]) assert.equal((await s.post(b)).status, 400)
  assert.equal(s.files.size, 0); assert.equal((await s.post({ ...good, words: '🎶'.repeat(160) })).status, 200)
})
test('keeps only the parts it knows, as one tidy line', async () => {
  const s = setup(); await s.post({ ...good, words: ' <b>Hi</b>\n\u202ethere\u0000 ', room: 'city', id: 'x', extra: 1 }); assert.deepEqual([...s.files.values()][0].value, { words: '<b>Hi</b> there', name: 'Sam', room: '' })
})
test('a robot that fills in the hidden box is thanked and ignored', async () => { const s = setup(); assert.equal((await s.post({ ...good, website: 'x' })).status, 200); assert.equal(s.files.size, 0) })
test('nothing can be managed without the password', async () => {
  const s = setup(); await s.post(good); for (const h of [{}, { authorization: 'Bearer ' }, { authorization: 'Bearer wrong' }]) for (const d of ['list', 'put', 'throw', 'take']) assert.ok([401, 429].includes((await s.post({ do: d, id: 'x' }, h)).status))
  assert.equal(s.files.size, 1); assert.equal((await s.boss({ do: 'list' })).status, 200, 'the owner still gets in')
})
test('without a good password set, nobody is the owner', async () => { for (const password of [undefined, '', 'short']) { const s = setup({ password }); assert.equal((await s.post({ do: 'list' }, { authorization: 'Bearer ' + (password ?? '') })).status, 503) } })
test('an id can never point at another file', async () => { const s = setup(); await s.post(good); const { waiting: [n] } = await s.boss({ do: 'list' }); await s.boss({ do: 'put', id: n.id }); for (const id of ['../wall', 'wall', n.id + '/../..', '', null, 5]) for (const d of ['put', 'throw', 'take']) assert.equal((await s.boss({ do: d, id })).status, 404); assert.equal((await s.wall()).length, 1) })
test('other sites, other formats and broken text are refused', async () => {
  const s = setup(); assert.equal((await s.post(good, { origin: 'https://elsewhere.test' })).status, 403); assert.equal((await s.post(good, { 'content-type': 'text/plain' })).status, 415)
  for (const raw of ['{', '[]', 'null', '5']) assert.equal((await s.post(0, {}, raw)).status, 400); assert.equal((await s.post(0, {}, JSON.stringify({ words: 'a'.repeat(5000) }))).status, 413); assert.equal(s.files.size, 0)
})
test('three notes at a time from one place', async () => { const s = setup(); for (let i = 0; i < 3; i++) assert.equal((await s.post(good)).status, 200); assert.equal((await s.post(good)).status, 429); assert.equal((await s.post(good, { 'x-real-ip': '2' })).status, 200); s.later(11 * 60e3); assert.equal((await s.post(good)).status, 200) })
test('a wall that changed meanwhile is never overwritten', async () => {
  const s = setup(); await s.post(good); await s.post(good); const { waiting: [a, b] } = await s.boss({ do: 'list' }); await s.boss({ do: 'put', id: a.id })
  const read = s.store.read; s.store.read = async p => { const r = await read(p); if (p === 'wall.json') s.files.get(p).tag = 'newer'; return r }
  assert.equal((await s.boss({ do: 'put', id: b.id })).status, 503); assert.ok(s.files.has(`waiting/${b.id}.json`), 'still waiting')
})
test('storage trouble gives an error that is not kept', async () => { const s = setup(); s.store.read = async () => { throw new Error() }; const r = await s.api.GET(); assert.equal(r.status, 503); assert.equal(r.headers.get('cache-control'), 'no-store') })
test('the limiter forgets', () => { let t = 0; const l = limiter(1, 10, () => t); assert.ok(l('a')); assert.ok(!l('a')); t = 10; assert.ok(l('a')) })
