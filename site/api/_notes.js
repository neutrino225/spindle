// The rules for notes: what may be sent in, who may approve it, and what the page gets to see.
// Notes wait in private storage as waiting/<id>.json. The approved ones are together in wall.json.
import { createHash, randomBytes, timingSafeEqual } from 'node:crypto'

const ROOMS = ['rain', 'gold', 'dusk'], ID = /^\d{13}-[0-9a-f]{12}$/, WORDS = 160, NAME = 40, WAITING = 100
const reply = (body, status = 200, headers = {}) => Response.json(body, { status, headers: { 'Cache-Control': 'no-store', 'X-Content-Type-Options': 'nosniff', ...headers } })
const no = (error, status = 400) => reply({ error }, status)
const hash = s => createHash('sha256').update(s).digest()
// One line of ordinary text: no control characters, nothing invisible that could turn the text around.
const tidy = s => typeof s === 'string' ? s.normalize('NFC').replace(/[\p{Cc}\p{Zl}\p{Zp}\s]+/gu, ' ').replace(/[\u061c\u200b\u200e\u200f\u202a-\u202e\u2060-\u2069\ufeff]/g, '').trim() : ''

// At most `most` tries in `span` from one place. It's only in memory, so no address is ever stored.
export function limiter(most, span, now = Date.now) {
  const seen = new Map()
  return who => {
    const t = now(); for (const [k, v] of seen) if (v.until <= t) seen.delete(k)
    const s = seen.get(who) ?? { count: 0, until: t + span }; seen.set(who, s); return ++s.count <= most
  }
}

export function notes({ store, password, purge = async () => {}, now = Date.now }) {
  const sends = limiter(3, 10 * 60e3, now), everyone = limiter(60, 24 * 3600e3, now), guesses = limiter(8, 10 * 60e3, now)
  const who = r => r.headers.get('x-real-ip') ?? 'unknown'
  const wall = async () => (await store.read('wall.json')) ?? { value: [], tag: null }

  async function show() {
    const { value } = await wall()
    return reply(value.map(({ words, name, room }) => ({ words, name, room })), 200, { 'Cache-Control': 'public, max-age=0, must-revalidate', 'Vercel-CDN-Cache-Control': 'max-age=86400', 'Vercel-Cache-Tag': 'notes' })
  }

  async function send(r, b) {
    if (b.website) return reply({ ok: true })                                                    // a box people can't see, so only a robot fills it in
    const words = tidy(b.words), name = tidy(b.name), room = ROOMS.includes(b.room) ? b.room : ''
    if (!words) return no('Write something on your note first.')
    if ([...words].length > WORDS || [...name].length > NAME) return no('That’s a little too long for a note.')
    if (b.show !== true) return no('Tick the box so we can put your note up.')
    if (!sends(who(r)) || !everyone('all')) return no('That’s a lot of notes. Try again later.', 429)
    await store.write(`waiting/${now()}-${randomBytes(6).toString('hex')}.json`, { words, name, room }); return reply({ ok: true })
  }

  function owner(r) {
    if (!password || password.length < 12) return no('Set NOTES_PASSWORD, with at least 12 characters, on Vercel first.', 503)
    const given = (r.headers.get('authorization') ?? '').replace(/^Bearer /, '')
    if (timingSafeEqual(hash(given), hash(password))) return null
    return guesses(who(r)) ? no('That isn’t the password.', 401) : no('Too many tries. Wait ten minutes.', 429)
  }

  async function manage(b) {
    if (b.do === 'list') {
      const { ids, more } = await store.list('waiting/', WAITING), got = await Promise.all(ids.map(async p => ({ id: p.slice(8, -5), ...(await store.read(p))?.value })))
      return reply({ waiting: got.filter(n => n.words && ID.test(n.id)), more, wall: (await wall()).value })
    }
    if (!ID.test(b.id)) return no('There’s no such note.', 404)
    const file = `waiting/${b.id}.json`
    if (b.do === 'throw') { await store.remove(file); return reply({ ok: true }) }
    if (b.do !== 'put' && b.do !== 'take') return no('There’s no such thing to do.')
    const { value, tag } = await wall(); let next
    if (b.do === 'put') {
      const note = (await store.read(file))?.value; if (!note) return no('There’s no such note.', 404)
      next = [...value.filter(n => n.id !== b.id), { id: b.id, words: note.words, name: note.name, room: note.room }]
    } else next = value.filter(n => n.id !== b.id)
    await store.write('wall.json', next, tag); if (b.do === 'put') await store.remove(file)      // on the wall first, so a note is never lost
    try { await purge() } catch { return reply({ ok: true, slow: true }) }
    return reply({ ok: true })
  }

  return {
    GET: async () => { try { return await show() } catch (e) { console.error('show', e?.name); return no('The wall can’t be read right now.', 503) } },
    POST: async r => {
      const from = r.headers.get('origin'); if (from && from !== new URL(r.url).origin && new URL(from).host !== r.headers.get('host')) return no('Send it from the page.', 403)
      if (!r.headers.get('content-type')?.startsWith('application/json')) return no('Send it from the page.', 415)
      let b; try { const t = await r.text(); if (t.length > 4000) return no('That’s a little too long for a note.', 413); b = JSON.parse(t) } catch { return no('That didn’t come through. Try again.') }
      if (!b || typeof b !== 'object' || Array.isArray(b)) return no('That didn’t come through. Try again.')
      try {
        if (!('do' in b)) return await send(r, b)
        return owner(r) ?? await manage(b)
      } catch (e) { console.error('notes', e?.name); return no(e?.name === 'BlobPreconditionFailedError' ? 'The wall changed meanwhile. Try again.' : 'Something went wrong. Try again in a moment.', 503) }
    },
  }
}
