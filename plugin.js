// QuickTimer's plugin. It runs in the phone app, fresh for each request, so it
// keeps no state. pebble-js-app.js stores what the watch sends.
Pebble.registerSourceHandler(function(request, respond) {
  var end = parseInt(localStorage.getItem('next_timer_end'), 10) || 0;
  if (end * 1000 > Date.now()) {
    respond.data({
      validUntilMs: end * 1000,
      instances: [{ instanceId: 'next', properties: { end: { timestamp: { value: end } } } }]
    });
  } else {
    respond.data({ validUntilMs: Date.now() + 60000, instances: [] });
  }
});
