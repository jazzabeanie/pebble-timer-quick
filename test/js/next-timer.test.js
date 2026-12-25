// The phone script and the plugin, run with a mocked Pebble object.
const test = require('node:test');
const assert = require('node:assert');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const ROOT = path.join(__dirname, '..', '..');
const NOW_MS = 1800000000000;
const NOW_S = NOW_MS / 1000;

// Run one script as a fresh program. `store` is the shared localStorage.
function load(file, store, extra) {
  const listeners = {};
  const sent = [];
  let source = null;
  const Pebble = Object.assign({
    addEventListener: (name, fn) => { listeners[name] = fn; },
    sendAppMessage: (message) => sent.push(message),
    openURL: () => {},
    registerSourceHandler: (fn) => { source = fn; },
  }, extra);
  vm.runInNewContext(fs.readFileSync(path.join(ROOT, file), 'utf8'), {
    Pebble,
    localStorage: {
      getItem: (key) => (key in store ? store[key] : null),
      setItem: (key, value) => { store[key] = String(value); },
    },
    console: { log: () => {} },
    Date: { now: () => NOW_MS },
    setTimeout: () => {},
  });
  return { listeners, sent, source: () => source };
}

const phone = (store, extra) => load('src/js/pebble-js-app.js', store, extra);

function read(store, item = 'next') {
  let reply;
  load('plugin.js', store).source()(
    { category: 'timer', item },
    { data: (d) => { reply = d; }, error: (code) => { reply = { error: code }; } });
  // Objects from another vm context: compare as plain JSON
  return JSON.parse(JSON.stringify(reply));
}

test('the phone script stores the value and asks for a refresh', () => {
  const store = {};
  const refreshed = [];
  const app = phone(store, { refreshSources: (s) => refreshed.push([...s]) });
  app.listeners.appmessage({ payload: { 18: NOW_S + 60 } });
  assert.strictEqual(store.next_timer_end, String(NOW_S + 60));
  assert.deepStrictEqual(refreshed, [['timer/next']]);
  // A timer message is not a settings request
  assert.strictEqual(app.sent.length, 0);
});

test('no refresh when the value is the same', () => {
  const store = { next_timer_end: String(NOW_S + 60) };
  let refreshes = 0;
  const app = phone(store, { refreshSources: () => refreshes++ });
  app.listeners.appmessage({ payload: { 18: NOW_S + 60 } });
  assert.strictEqual(refreshes, 0);
});

test('the phone script works without refreshSources', () => {
  const store = {};
  phone(store).listeners.appmessage({ payload: { 18: 0 } });
  assert.strictEqual(store.next_timer_end, '0');
});

test('a failing refreshSources keeps the stored value', () => {
  const store = {};
  const app = phone(store, { refreshSources: () => { throw new Error('no'); } });
  app.listeners.appmessage({ payload: { 18: NOW_S + 60 } });
  assert.strictEqual(store.next_timer_end, String(NOW_S + 60));
});

test('a settings request still gets the settings', () => {
  const app = phone({});
  app.listeners.appmessage({ payload: { 11: 1 } });
  assert.strictEqual(app.sent.length, 1);
});

test('the plugin gives a future time', () => {
  const reply = read({ next_timer_end: String(NOW_S + 60) });
  assert.strictEqual(reply.validUntilMs, NOW_MS + 60000);
  assert.deepStrictEqual(reply.instances, [{
    instanceId: 'next',
    properties: { end: { timestamp: { value: NOW_S + 60 } } },
  }]);
});

for (const [name, store] of [
  ['past time', { next_timer_end: String(NOW_S - 1) }],
  ['no timer', { next_timer_end: '0' }],
  ['nothing stored', {}],
]) {
  test('the plugin gives no timer: ' + name, () => {
    const reply = read(store);
    assert.deepStrictEqual(reply.instances, []);
    assert.ok(reply.validUntilMs > NOW_MS);
  });
}

test('the manifest offers only timer/next', () => {
  const manifest = JSON.parse(fs.readFileSync(path.join(ROOT, 'package.json'), 'utf8'));
  const sources = manifest.pebble.plugin.sources;
  assert.deepStrictEqual(sources.map((s) => s.category), ['timer']);
  assert.deepStrictEqual(sources[0].items, ['next']);
});
