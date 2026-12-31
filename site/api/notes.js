// GET gives the notes on the wall. POST sends one in or, with the password, manages them.
import { put, get, list, del } from '@vercel/blob'
import { dangerouslyDeleteByTag } from '@vercel/functions'
import { notes } from './_notes.js'

const access = 'private'
const store = {
  async read(path) { const r = await get(path, { access, useCache: false }); return r?.statusCode === 200 ? { value: await new Response(r.stream).json(), tag: r.blob.etag } : null },
  // With a tag it only writes if nobody else has since; without one the file must be new.
  write: (path, value, tag) => put(path, JSON.stringify(value), { access, contentType: 'application/json', ...(tag ? { allowOverwrite: true, ifMatch: tag } : {}) }),
  async list(prefix, limit) { const r = await list({ prefix, limit }); return { ids: r.blobs.map(b => b.pathname), more: r.hasMore } },
  remove: path => del(path),
}
export const { GET, POST } = notes({ store, password: process.env.NOTES_PASSWORD, purge: () => dangerouslyDeleteByTag('notes') })
