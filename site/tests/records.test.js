import test from 'node:test'
import assert from 'node:assert/strict'
import { records } from '../api/_records.js'
import { newCode, isCode, place, lock, unlock } from '../record-lock.js'
import { read } from '../record-link.js'
const song = { t: 'Arz Kiya Hai | Coke Studio Bharat', a: 'Anuv Jain', n: 'You get to hear this again soon ;)', b: 'Love' }, longest = { t: '🎶'.repeat(200), a: '🎶'.repeat(200), l: '🎶'.repeat(200), n: '🎶'.repeat(80), b: '🎶'.repeat(24), s: 'a'.repeat(22), m: '1'.repeat(20), c: 'https://is1-ssl.mzstatic.com/image/' + 'a'.repeat(300) }
function setup() {
  const files = new Map(), store = { read: async p => files.get(p) ?? null, add: async (p, v) => { if (files.has(p)) throw new Error('there'); files.set(p, v) } }, api = records({ store })
  const post = (b, h = {}) => api.POST(new Request('https://spindle.test/api/records', { method: 'POST', headers: { 'content-type': 'application/json', origin: 'https://spindle.test', 'x-real-ip': '1', ...h }, body: typeof b === 'string' ? b : JSON.stringify(b) }))
  return { files, post, get: id => api.GET(new Request('https://spindle.test/api/records?id=' + id)) }
}
test('a code is short, new every time and never taken for a long link', () => {
  const all = new Set(Array.from({ length: 2000 }, newCode)); assert.equal(all.size, 2000); for (const c of all) assert.ok(isCode(c) && !read(c)); for (const l of ['t=Harlem&a=B', 't=Harlemabcd', '', 'send&t=a', 'abc']) assert.ok(!isCode(l), l)
})
test('a record goes there and back, and only the link opens it', async () => {
  const s = setup()
  for (const r of [song, longest, { t: 'x' }]) {
    const code = newCode(), id = await place(code), box = await lock(r, code); assert.equal((await s.post({ id, box })).status, 200)
    const got = await s.get(id); assert.equal(got.status, 200); assert.match(got.headers.get('cache-control'), /public/); const back = (await got.json()).box; assert.deepEqual(await unlock(back, code), r); assert.equal(await unlock(back, newCode()), null)
  }
  const kept = JSON.stringify([...s.files]); for (const w of ['Anuv', 'hear', 'Love', btoa('You get').slice(0, 8)]) assert.ok(!kept.includes(w), w)
})
test('the size says nothing about the note', async () => assert.equal((await lock({ t: 'a' }, newCode())).length, (await lock(song, newCode())).length))
test('what comes out is checked like any link', async () => { const c = newCode(); assert.deepEqual(await unlock(await lock({ t: ' a\u202e ', c: 'https://bad.test/x', z: 1 }, c), c), { t: 'a' }); assert.equal(await unlock(await lock({ n: 'no song' }, c), c), null); assert.equal(await unlock('nonsense', c), null) })
test('a record is never replaced', async () => { const s = setup(), c = newCode(), id = await place(c), box = await lock(song, c); await s.post({ id, box }); assert.equal((await s.post({ id, box: await lock({ t: 'x' }, c) })).status, 503); assert.equal([...s.files.values()][0], box) })
test('refuses anything else', async () => {
  const s = setup(), id = await place('a'), box = await lock(song, newCode())
  for (const b of ['', '{', 'null', '[]', { id }, { box }, { id: '../wall', box }, { id, box: 'short' }, { id, box: '<'.repeat(200) }, { id, box: [box] }, { id: [id], box }]) assert.equal((await s.post(b)).status, 400, JSON.stringify(b))
  assert.equal((await s.post({ id, box: 'a'.repeat(7000) })).status, 413); assert.equal((await s.post({ id, box }, { origin: 'https://bad.test' })).status, 403); assert.equal((await s.post({ id, box }, { 'content-type': 'text/plain' })).status, 415)
  for (const i of ['', 'x', '../wall', id]) assert.equal((await s.get(i)).status, 404); assert.equal(s.files.size, 0)
})
test('nobody can fill the shelf', async () => { const s = setup(), all = []; for (let i = 0; i < 25; i++) { const c = newCode(); all.push((await s.post({ id: await place(c), box: await lock(song, c) })).status) } assert.equal(all.filter(x => x === 200).length, 20); assert.equal(all.at(-1), 429) })
