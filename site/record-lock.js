// Short links. The sender's browser locks the record with a code it makes up, and we keep only the locked copy.
// The code is in the link after the #, which browsers never send, so whoever has the link can open the record and we can't.
import { read, write } from './record-link.js'
const LETTERS = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789', BLOCK = 512, utf8 = new TextEncoder()
export const isCode = s => /^[A-Za-z0-9]{12}$/.test(s)
export function newCode() {
  let s = ''; while (s.length < 12) for (const b of crypto.getRandomValues(new Uint8Array(16))) if (b < 248 && s.length < 12) s += LETTERS[b % 62]      // 248 is 4 times 62, so each letter is as likely
  return s
}
const digest = async s => new Uint8Array(await crypto.subtle.digest('SHA-256', utf8.encode(s)))
/// Where the locked copy is kept. The code can't be worked out from it.
export const place = async code => [...(await digest('spindle place ' + code)).slice(0, 16)].map(b => b.toString(16).padStart(2, '0')).join('')
const key = async (code, use) => crypto.subtle.importKey('raw', await digest('spindle key ' + code), 'AES-GCM', false, [use])
const base64 = b => btoa(Array.from(b, c => String.fromCharCode(c)).join('')), bytes = s => Uint8Array.from(atob(s), c => c.charCodeAt(0))

export async function lock(record, code) {
  const text = utf8.encode(JSON.stringify(record)), full = new Uint8Array(Math.ceil(text.length / BLOCK) * BLOCK).fill(32); full.set(text)      // filled up with spaces, so its size says nothing about the note
  const iv = crypto.getRandomValues(new Uint8Array(12)), shut = new Uint8Array(await crypto.subtle.encrypt({ name: 'AES-GCM', iv }, await key(code, 'encrypt'), full)), all = new Uint8Array(12 + shut.length)
  all.set(iv); all.set(shut, 12); return base64(all)
}
/// Checked like any other link afterwards: whoever locked it could have put anything in it.
export async function unlock(box, code) {
  try { const b = bytes(box), open = await crypto.subtle.decrypt({ name: 'AES-GCM', iv: b.slice(0, 12) }, await key(code, 'decrypt'), b.slice(12)); return read(write(JSON.parse(new TextDecoder().decode(open)))) } catch { return null }
}
