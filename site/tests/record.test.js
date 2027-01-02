import test from 'node:test'
import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { read, write, same, closest } from '../record-link.js'
const lines = readFileSync(new URL('../../app/Tests/Fixtures/records.txt', import.meta.url), 'utf8').split('\n').filter(l => l && !l.startsWith('#')).map(l => l.split('\t'))

test('links are read as the apps read them', () => { for (const [, from, to] of lines.filter(l => l[0] === 'read')) { const r = read(from); assert.equal(r ? write(r) : 'nothing', to, from) } })
test('the same song is known in either player', () => { for (const [, t, a, u, b, is] of lines.filter(l => l[0] === 'same')) assert.equal(same({ t, a }, { t: u, a: b }), is === 'yes', `${t} / ${u}`) })
test('there is something of both to try', () => assert.ok(lines.length > 20))
test('a remix never stands in for the song', () => {
  const x = (trackName, collectionName, artistName = 'The Weeknd') => ({ trackName, collectionName, artistName }), all = [x('Blinding Lights (Remix)', 'After Hours'), x('Blinding Lights', 'Hits'), x('Blinding Lights', 'After Hours'), x('Blinding Lights', 'After Hours', 'Somebody')]
  const mine = { t: 'Blinding Lights', a: 'The Weeknd' }; assert.equal(closest({ ...mine, l: 'After Hours' }, all), all[2]); assert.equal(closest(mine, all), all[1]); assert.equal(closest(mine, all.slice(0, 1)), all[0]); assert.equal(closest(mine, all.slice(3)), undefined)
})
