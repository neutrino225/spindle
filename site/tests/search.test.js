import test from 'node:test'
import assert from 'node:assert/strict'
import { readFileSync, existsSync } from 'node:fs'
const read = p => readFileSync(new URL('../' + p, import.meta.url), 'utf8'), home = read('index.html'), site = 'https://spindleapp.vercel.app'
test('what search engines are told about the app can be read, and is on the page', () => {
  const g = JSON.parse(home.match(/<script type="application\/ld\+json">([\s\S]+?)<\/script>/)[1])['@graph'], app = g.find(x => x['@type'] === 'SoftwareApplication')
  assert.equal(app.offers.price, '0'); assert.ok(home.includes(`<meta name="description" content="${app.description}">`)); assert.ok(!app.aggregateRating)          // no ratings until there are real ones
})
test('the title and description fit in a search result', () => { assert.ok(home.match(/<title>(.+)<\/title>/)[1].length <= 60); assert.ok(home.match(/name="description" content="(.+?)"/)[1].length <= 160) })
test('the sitemap lists the public pages only, by the address each page gives itself', () => {
  const all = [...read('sitemap.xml').matchAll(/<loc>(.+?)<\/loc>/g)].map(m => m[1]); assert.deepEqual(all, [site + '/', site + '/changelog'])
  for (const [i, f] of ['index.html', 'changelog.html'].entries()) { assert.ok(read(f).includes(`rel="canonical" href="${all[i]}"`)); assert.ok(!read(f).includes('noindex')) }
  for (const f of ['record.html', 'notes.html']) assert.ok(read(f).includes('noindex')); assert.ok(read('robots.txt').includes(site + '/sitemap.xml'))
})
test('the icons are there', () => { for (const f of ['favicon.ico', 'apple-touch-icon.png', 'icon.svg']) assert.ok(existsSync(new URL('../' + f, import.meta.url))) })
