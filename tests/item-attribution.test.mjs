import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';

const html = fs.readFileSync(new URL('../web/index.html', import.meta.url), 'utf8');
const functions = ['itemText', 'openingRecord', 'chestHistory', 'exploredNamesAt', 'discText', 'discKnown', 'applyObjects'];
const source = functions.map(name => {
  const start = html.indexOf(`  function ${name}(`);
  const end = html.indexOf('\n  }', start);
  assert.ok(start >= 0 && end > start, `Production helper ${name} exists`);
  return html.slice(start, end + 4);
}).join('\n');

function context() {
  const state = {
    language: 'en', DISC: null, EXP: null, findsData: null,
    t: (text, args = {}) => text.replace('{count}', args.count),
    fmtDay: value => `day-${value}`, fmtAgo: value => `ago-${value}`, lootState: () => ({left: 5}),
  };
  state.discNames = () => [...new Set([...Object.keys(state.DISC?.players || {}), ...Object.keys(state.EXP?.players || {})])];
  state.exploredAt = (x, z) => state.exploredNamesAt(x, z).some(name => state.discNames().includes(name));
  vm.createContext(state);
  vm.runInContext(source, state);
  return state;
}

test('opening author remains visible while a chest is full or empty', () => {
  const c = context();
  const record = {by: 'Alice', at: 10};
  for (const empty of [false, true]) {
    const tip = c.chestHistory(record, {empty, at: 20});
    assert.ok(tip.includes(empty ? 'Looted' : 'Still full'));
    assert.ok(tip.includes('Opened by Alice, day-10'));
    assert.ok(tip.includes('Observed on day-20'));
  }
});

test('unknown actors are explicit and player names cannot inject tooltip HTML', () => {
  const c = context();
  assert.ok(c.chestHistory({by: '', at: 1}, null).includes('Unknown player'));
  const tip = c.chestHistory({by: '<img src=x> & Alice', at: 1}, null);
  assert.ok(tip.includes('&lt;img src=x&gt; &amp; Alice'));
  assert.ok(!tip.includes('<img'));
  assert.ok(!c.chestHistory(null, {empty: true, at: 1}).includes('Opened by'));
});

test('world-only chests can recover the matching saved opening', () => {
  const c = context();
  c.findsData = {chests: [{x: 101, z: 100, by: 'Storage owner', rl: false}, {x: 100, z: 100, by: 'Alice'}, {x: 110, z: 110, by: 'Bob'}]};
  assert.equal(c.openingRecord({x: 101, z: 100}).by, 'Alice');
  assert.equal(c.openingRecord({x: 300, z: 300}), null);
});

test('unkeyed items list per-player explored areas including offline history', () => {
  const c = context();
  c.EXP = {cells: 4, cellMetres: 20, players: {'Alice & Bob': new Uint8Array([0b00100000, 0]), Offline: new Uint8Array([0b00100000, 0])}};
  const tip = c.discText([0, 25, 0, 25]);
  assert.ok(tip.includes('Area explored by Alice &amp; Bob, Offline'));
  assert.ok(!tip.includes('Opened by'));
  assert.equal(c.discText([0, -1, 0, 25]), '');
});

test('unsupported discovery layouts fall back to explored areas without inventing knowledge', () => {
  const c = context();
  const point = Object.assign([0, 25, 0, 25], {k: 42});
  c.DISC = {live: false, players: {Alice: {keys: new Set()}}};
  c.EXP = {cells: 4, cellMetres: 20, players: {Alice: new Uint8Array([0b00100000, 0])}};
  assert.ok(c.discText(point).includes('Area explored by Alice'));
  assert.equal(c.discKnown(point), true);
  c.EXP = null;
  assert.equal(c.discText(point), '');
  assert.equal(c.discKnown(point), null);
});

test('confirmed discovery keys keep their original attribution and filtering', () => {
  const c = context();
  const point = Object.assign([0, 25, 0, 25], {k: 42});
  c.DISC = {live: true, players: {Alice: {keys: new Set([42])}, Bob: {keys: new Set()}}};
  assert.equal(c.discText(point), ' · Discovered by Alice');
  assert.equal(c.discKnown(point), true);
  c.DISC.live = false;
  assert.equal(c.discKnown(point), true); // Existing persisted knowledge remains valid.
  c.DISC.live = true;
  point.k = 99;
  assert.equal(c.discKnown(point), false);
  assert.equal(c.discText(point), ' · Not discovered yet');
});
test('legacy tombstone payloads do not create map categories or markers', () => {
  const c = context();
  const data = {categories: [], pois: []};
  c.applyObjects(data, {chests: [], switches: [], tombstones: [{x: 100, y: 20, z: 200, loaded: true}]});
  assert.equal(data.categories.length, 0);
  assert.equal(data.pois.length, 0);
});

test('offline player indicators render without character-report actions or requests', () => {
  const start = html.indexOf('  function renderOfflinePlayers(');
  const end = html.indexOf('\n  }', start);
  const rows = new Map();
  function element(tag) {
    return {
      tag, children: [], attributes: {}, name: {textContent: ''},
      prepend(child) { this.children.unshift(child); },
      setAttribute(name, value) { this.attributes[name] = value; },
      querySelector(selector) { return selector === '.name' ? this.name : null; },
      remove() {},
    };
  }
  const state = {offlineRows: rows, document: {createElement: element}, fetch: () => assert.fail('Unexpected request')};
  vm.createContext(state);
  vm.runInContext(html.slice(start, end + 4), state);
  const list = {children: [], appendChild(child) { this.children.push(child); }};
  state.renderOfflinePlayers(['Alice'], list, {playerHistory: {players: {Alice: {steamId: '76561199244298543'}}}});
  assert.equal(list.children.length, 1);
  const row = list.children[0];
  assert.equal(row.name.textContent, 'Alice');
  assert.equal(row.children[0].tag, 'span');
  assert.equal(row.children[0].className, 'dot');
  assert.equal(row.children[0].attributes['aria-hidden'], 'true');
  assert.equal(row.children[0].onclick, undefined);
});
