// POST keeps a locked record, GET gives it back. Nobody here can open one.
import { put, get } from '@vercel/blob'
import { records } from './_records.js'

const access = 'private'
export const { GET, POST } = records({ store: {
  async read(path) { const r = await get(path, { access }); return r?.statusCode === 200 ? await new Response(r.stream).json() : null },
  add: (path, box) => put(path, JSON.stringify(box), { access, contentType: 'application/json' }),      // fails if it is already there, so no record can be swapped for another
} })
