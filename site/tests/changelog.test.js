import test from 'node:test'
import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { page } from '../changelog.mjs'
const read = p => readFileSync(new URL(p, import.meta.url), 'utf8')
test('the page says what CHANGELOG.md says', () => assert.equal(read('../changelog.html'), page(read('../../CHANGELOG.md')), 'run: node changelog.mjs'))
test('every version is there, newest first', () => {
  const v = [...read('../changelog.html').matchAll(/id="v([\d.]+)"/g)].map(m => m[1]); assert.ok(v.length >= 8); assert.equal(v.at(-1), '1.0.0')
  const n = s => s.split('.').reduce((a, b) => a * 1000 + +b, 0); assert.deepEqual(v, [...v].sort((a, b) => n(b) - n(a)))
})
test('nothing in the file can become code on the page', () => assert.ok(!page('## 1.0.0, 1 May 2027\n\n**A <script>**\n\n- **x:** <img onerror=1> [a](javascript:1)').match(/<img|<script|href="javascript/)))
