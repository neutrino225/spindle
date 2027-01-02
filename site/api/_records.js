// Records people send each other, locked before they get here. What can be checked is only their shape.
import { limiter } from './_notes.js'
const ID = /^[0-9a-f]{32}$/, BOX = /^[A-Za-z0-9+/]{100,6000}={0,2}$/
const reply = (body, status = 200, headers = {}) => Response.json(body, { status, headers: { 'Cache-Control': 'no-store', 'X-Content-Type-Options': 'nosniff', ...headers } })

export function records({ store, now = Date.now }) {
  const sends = limiter(20, 10 * 60e3, now), everyone = limiter(300, 24 * 3600e3, now), file = id => `records/${id}.json`
  return {
    GET: async r => {
      const id = new URL(r.url).searchParams.get('id') ?? ''; if (!ID.test(id)) return reply({ error: 'There’s no such record.' }, 404)
      try {
        const box = await store.read(file(id)); if (!box) return reply({ error: 'There’s no such record.' }, 404)
        return reply({ box }, 200, { 'Cache-Control': 'public, max-age=86400', 'Vercel-CDN-Cache-Control': 'max-age=2592000' })      // it never changes, so storage is asked once
      } catch (e) { console.error('records read', e?.name); return reply({ error: 'Try again in a moment.' }, 503) }
    },
    POST: async r => {
      const from = r.headers.get('origin'); if (from && from !== new URL(r.url).origin && new URL(from).host !== r.headers.get('host')) return reply({ error: 'Send it from the page.' }, 403)
      if (!r.headers.get('content-type')?.startsWith('application/json')) return reply({ error: 'Send it from the page.' }, 415)
      let b; try { const t = await r.text(); if (t.length > 6200) return reply({ error: 'That’s too long.' }, 413); b = JSON.parse(t) } catch { return reply({ error: 'That didn’t come through.' }, 400) }
      if (typeof b?.id !== 'string' || typeof b.box !== 'string' || !ID.test(b.id) || !BOX.test(b.box)) return reply({ error: 'That didn’t come through.' }, 400)
      if (!sends(r.headers.get('x-real-ip') ?? 'unknown') || !everyone('all')) return reply({ error: 'That’s a lot of records. Try again later.' }, 429)
      try { await store.add(file(b.id), b.box); return reply({ ok: true }) } catch (e) { console.error('records', e?.name); return reply({ error: 'Try again in a moment.' }, 503) }
    },
  }
}
