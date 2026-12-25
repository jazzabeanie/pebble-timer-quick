// PROTOTYPE (next-timer plugin). Runs in the phone app, fresh for each request.
// It reads what pebble-js-app.js stored.
function nextEnd() {
  return parseInt(localStorage.getItem('next_end'), 10) || 0;
}

function debugText() {
  var d = {};
  try { d = JSON.parse(localStorage.getItem('next_debug')) || {}; } catch (e) {}
  return 'rdy ' + d.ready + ' ack ' + d.ack + ' exit ' + d.exitAck + ' ref ' + d.refresh;
}

Pebble.registerSourceHandler(function(request, respond) {
  if (request.item === 'debug') {
    respond.data({
      validUntilMs: Date.now() + 60000,
      instances: [{ instanceId: 'debug', properties: {
        text: { shortText: { text: debugText() }, longText: { text: debugText() } }
      } }]
    });
    return;
  }
  var end = nextEnd();
  if (end * 1000 > Date.now()) {
    respond.data({
      validUntilMs: end * 1000,
      instances: [{ instanceId: 'next', properties: { end: { timestamp: { value: end } } } }]
    });
  } else {
    respond.data({ validUntilMs: Date.now() + 60000, instances: [] });
  }
});
