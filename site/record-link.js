// A record that someone sends: the song, a note and a name, written out as it is in the link, after the #, which browsers never send to a server. Short links: record-lock.js.
// The Mac app (Record.swift) and the Windows app (record.cpp) follow the same rules. app/Tests/Fixtures/records.txt keeps the three in step.
// Whoever made the link could have put anything in it, so nothing is taken as it comes.
const LIMITS = { t: 200, a: 200, l: 200, n: 80, b: 24 }                       // title, artist, album, note, and who it is from
const IDS = { s: /^[A-Za-z0-9]{22}$/, m: /^[0-9]{1,20}$/, c: /^https:\/\/(i\.scdn\.co\/image\/[a-z0-9]{1,80}|is[0-9]-ssl\.mzstatic\.com\/image\/[A-Za-z0-9\/_.-]{1,300})$/ }     // on Spotify, on Apple Music, and the cover
const HIDDEN = /[\u0000-\u0020\u007f-\u00a0\u2028-\u202f\u200b\u200e\u200f\u2066-\u2069\ufeff]+/g      // gaps of every kind, and marks that turn writing round

export const tidy = (text, most) => [...text.replace(HIDDEN, ' ').trim()].slice(0, most).join('').trim()
export function read(fragment) {
  const r = {}
  for (const part of fragment.split('&')) {
    const k = part.slice(0, 1), at = part.indexOf('='); if (at !== 1 || k in r) continue
    let v; try { v = decodeURIComponent(part.slice(2)) } catch { continue }
    if (k in LIMITS) v = tidy(v, LIMITS[k]); else if (!IDS[k]?.test(v)) continue
    if (v) r[k] = v
  }
  return r.t ? r : null
}
export const write = r => ['t', 'a', 'l', 's', 'm', 'c', 'n', 'b'].filter(k => r[k]).map(k => k + '=' + encodeURIComponent(r[k]).replace(/[!'()*]/g, c => '%' + c.charCodeAt(0).toString(16).toUpperCase())).join('&')

// Players write the same song in slightly different ways: "Harlem", "Harlem (Remastered)", "Harlem - Live".
const plain = s => s.replace(/[A-Z]/g, c => c.toLowerCase()).replace(/[\u0000-\u002f\u003a-\u0040\u005b-\u0060\u007b-\u007f]/g, '')
export const titleKey = s => { const cut = s.split(/ [(\[-]/)[0]; return plain(cut) || plain(s) }
/// Of Apple's answers, the one that is this song: the very same title counts most, so a remix never comes first, then the album.
export function closest(mine, all) {
  const score = x => 2 * (plain(x.trackName ?? '') === plain(mine.t)) + (!!mine.l && plain(x.collectionName ?? '') === plain(mine.l))
  return all.filter(x => same(mine, { t: x.trackName ?? '', a: x.artistName ?? '' })).sort((x, y) => score(y) - score(x))[0]
}
export const same = (a, b) => {
  const x = plain(a.a ?? ''), y = plain(b.a ?? ''); return !!titleKey(a.t) && titleKey(a.t) === titleKey(b.t) && (!x || !y || x.includes(y) || y.includes(x))
}
