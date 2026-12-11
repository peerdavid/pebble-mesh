// Plugin corners: any of the four corners can show a value from a Pebble
// plugin (phone app 2.0+) instead of a built-in complication.
//
// The watch only knows "this corner shows plugin data" (INFO_TYPE_PLUGIN);
// which plugin source/property feeds it is kept here, on the phone. Each
// update is sent as one message per corner: PLUGIN_SLOT, PLUGIN_TEXT,
// PLUGIN_ENDS_AT (epoch seconds, 0 = none; the watch then shows a countdown
// it updates itself every minute) and, when the icon changed,
// PLUGIN_ICON_WIDTH/HEIGHT/PALETTE/PIXELS (width 0 = no icon).
//
// On phone apps without plugin support every function here is a no-op and
// the settings page looks exactly like before.

var INFO_TYPE_PLUGIN = 10;
var VALUE_PREFIX = 'P|';
var NUM_SLOTS = 4;
var STORAGE_PREFIX = 'PLUGIN_SLOT_';

var subscriptions = [];
var lastSent = [];
var sendFn = null;

function log(message) {
  console.log('[Plugins] ' + message);
}

function isSupported() {
  return typeof Pebble !== 'undefined' &&
         typeof Pebble.enumeratePlugins === 'function' &&
         typeof Pebble.subscribeToSource === 'function';
}

function enumerate() {
  if (!isSupported()) return [];
  try {
    return Pebble.enumeratePlugins() || [];
  } catch (e) {
    log('enumeratePlugins failed: ' + e.message);
    return [];
  }
}

function pluginName(plugin) {
  return plugin.displayName || plugin.name || plugin.title || 'Plugin';
}

function pluginId(plugin) {
  return plugin.uuid || plugin.id || '';
}

function humanize(name) {
  var text = String(name || '').replace(/_/g, ' ');
  return text.charAt(0).toUpperCase() + text.slice(1);
}

function hasShape(shapes, shape) {
  return shapes.indexOf(shape) !== -1;
}

// --- Slot specs ---------------------------------------------------------
// A spec is what a settings option value encodes:
//   P|<plugin uuid>|<category>|<item>|<property>|<icon property or empty>

function encodeSpec(spec) {
  return VALUE_PREFIX + [spec.plugin, spec.category, spec.item, spec.property, spec.iconProperty || ''].join('|');
}

function decodeSpec(value) {
  if (typeof value !== 'string' || value.indexOf(VALUE_PREFIX) !== 0) return null;
  var parts = value.substring(VALUE_PREFIX.length).split('|');
  if (parts.length < 4 || !parts[1] || !parts[2] || !parts[3]) return null;
  return {
    plugin: parts[0],
    category: parts[1],
    item: parts[2],
    property: parts[3],
    iconProperty: parts[4] || ''
  };
}

function isPluginValue(value) {
  return decodeSpec(value) !== null;
}

function loadSpec(slot) {
  return decodeSpec(localStorage.getItem(STORAGE_PREFIX + slot));
}

function saveSpec(slot, value) {
  if (isPluginValue(value)) {
    localStorage.setItem(STORAGE_PREFIX + slot, value);
  } else {
    localStorage.removeItem(STORAGE_PREFIX + slot);
  }
}

// --- Settings page --------------------------------------------------------

// Technical properties that make no sense as a corner value
var HIDDEN_PROPERTY = /(^|_)(id|code|uuid)$|^utc_offset$/;

// One group per installed plugin (sorted by plugin name) with every value the
// watch can show in a corner: a short text, a number, or a point in time
// (shown as a countdown, e.g. a timer's end). Values keep
// the order the plugin declares them in, which usually puts the important
// ones first. The icon comes from the same property when it has one, else
// from the first property of that source offering a (monochrome) icon.
function listGroups() {
  var groups = [];
  enumerate().forEach(function(plugin) {
    var sources = plugin.sources || [];
    var options = [];
    sources.forEach(function(source) {
      var properties = source.properties || {};
      var names = Object.keys(properties);
      var sourceIcon = '';
      names.forEach(function(name) {
        if (!sourceIcon && hasShape(properties[name] || [], 'icon')) sourceIcon = name;
      });
      log(pluginName(plugin) + ' ' + source.category + '/' + (source.items || []).join(',') +
          ' refresh ' + source.suggestedRefreshIntervalSec + 's: ' + JSON.stringify(properties));
      var items = source.items || [];
      // Name the item only where the property alone would be ambiguous
      var showItem = items.length > 1 || sources.length > 1;
      items.forEach(function(item) {
        names.forEach(function(name) {
          var shapes = properties[name] || [];
          if (HIDDEN_PROPERTY.test(name)) return;
          var isText = hasShape(shapes, 'shortText') || hasShape(shapes, 'numericValue');
          var isCountdown = !isText && hasShape(shapes, 'timestamp');
          if (!isText && !isCountdown) return;
          var details = [];
          if (isCountdown) details.push('countdown');
          if (showItem) details.push(humanize(item));
          options.push({
            label: humanize(name) + (details.length ? ' (' + details.join(', ') + ')' : ''),
            value: encodeSpec({
              plugin: pluginId(plugin),
              category: source.category,
              item: item,
              property: name,
              iconProperty: hasShape(shapes, 'icon') ? name : sourceIcon
            })
          });
        });
      });
    });
    if (options.length > 0) groups.push({ label: pluginName(plugin), value: options });
  });
  groups.sort(function(a, b) {
    var x = a.label.toLowerCase();
    var y = b.label.toLowerCase();
    return x < y ? -1 : x > y ? 1 : 0;
  });
  return groups;
}

// Returns a copy of the Clay config with one group per plugin appended to
// the four layout selects, below the built-in choices. Unchanged when no
// plugin is installed or supported.
function extendClayConfig(clayConfig) {
  var groups = listGroups();
  if (groups.length === 0) return clayConfig;
  log(groups.length + ' plugins offer values for corners');

  var copy = JSON.parse(JSON.stringify(clayConfig));
  var layoutKeys = ['LAYOUT_UPPER_LEFT', 'LAYOUT_UPPER_RIGHT', 'LAYOUT_LOWER_LEFT', 'LAYOUT_LOWER_RIGHT'];
  (function visit(items) {
    items.forEach(function(item) {
      if (item.items) visit(item.items);
      if (item.type === 'select' && layoutKeys.indexOf(item.messageKey) !== -1) {
        item.options = item.options.concat(groups);
      }
    });
  })(copy);
  return copy;
}

// --- Value formatting -----------------------------------------------------

function formatNumber(number) {
  var value = Number(number.value);
  if (!isFinite(value)) return '';
  var text = (Math.abs(value) >= 100 || value === Math.round(value))
    ? String(Math.round(value))
    : String(Math.round(value * 10) / 10);
  return text + (number.unit || '');
}

function bytesOf(base64) {
  var binary = atob(base64);
  var bytes = [];
  for (var i = 0; i < binary.length; i++) bytes.push(binary.charCodeAt(i));
  return bytes;
}

// --- Subscriptions --------------------------------------------------------

// Must match PLUGIN_ICON_SIZE in src/c/plugin.c
function iconSize() {
  var info = Pebble.getActiveWatchInfo && Pebble.getActiveWatchInfo();
  var platform = info && info.platform;
  var large = platform === 'emery' || platform === 'gabbro';
  return large ? 36 : 28;
}

// Sends only what changed since the last message for this slot.
function sendSlot(slot, text, icon, endsAt) {
  var last = lastSent[slot] || {};
  var message = { 'PLUGIN_SLOT': slot };
  var changed = false;
  endsAt = endsAt || 0;

  if (text !== last.text || endsAt !== last.endsAt) {
    message.PLUGIN_TEXT = text;
    message.PLUGIN_ENDS_AT = endsAt;
    changed = true;
  }

  var iconKey = icon ? icon.pixels + '/' + icon.palette : '';
  if (icon !== undefined && iconKey !== last.iconKey) {
    if (icon) {
      message.PLUGIN_ICON_WIDTH = icon.width;
      message.PLUGIN_ICON_HEIGHT = icon.height;
      message.PLUGIN_ICON_PALETTE = bytesOf(icon.palette);
      message.PLUGIN_ICON_PIXELS = bytesOf(icon.pixels);
    } else {
      message.PLUGIN_ICON_WIDTH = 0;
    }
    changed = true;
  }

  if (!changed) return;
  lastSent[slot] = {
    text: text,
    endsAt: endsAt,
    iconKey: icon !== undefined ? iconKey : last.iconKey
  };
  // If the message is lost, forget what was "sent" so the next update (even
  // with the same value) is sent again instead of being skipped as unchanged.
  sendFn('plugin_' + slot, message, function() { lastSent[slot] = {}; });
}

function onData(slot, spec, envelope) {
  var instance = envelope && envelope.instances && envelope.instances[0];
  var properties = (instance && instance.properties) || {};
  var payloads = properties[spec.property] || {};
  var number = payloads.numericValue;
  var text = (payloads.shortText && payloads.shortText.text) || (number ? formatNumber(number) : '');
  var iconPayloads = spec.iconProperty ? (properties[spec.iconProperty] || {}) : {};
  var icon = iconPayloads.icon || null;

  // A point in time: the watch counts down to it on its own, so the corner
  // stays exact between plugin refreshes. A paused timer shows "Paused".
  var endsAt = 0;
  if (!text && payloads.timestamp && isFinite(Number(payloads.timestamp.value))) {
    var paused = properties.paused && properties.paused.boolean && properties.paused.boolean.value;
    if (paused) {
      text = 'Paused';
    } else {
      endsAt = Math.round(Number(payloads.timestamp.value));
    }
  }
  sendSlot(slot, text || '--', icon, endsAt);
}

function onError(slot, spec, err) {
  var code = (err && err.code) || 'UNKNOWN';
  log(spec.category + '/' + spec.item + '/' + spec.property + ': ' + code);
  // Transient errors keep the last value on the watch.
  if (code === 'PERMISSION_DENIED') {
    sendSlot(slot, 'Allow?', null);
  } else if (code === 'AUTH_REQUIRED') {
    sendSlot(slot, 'Login', null);
  } else if (code === 'PLUGIN_UNAVAILABLE' || code === 'INVALID_REQUEST') {
    sendSlot(slot, '--', null);
  }
}

// The shapes the plugin declares for each property of this spec's source
function declaredProperties(spec) {
  var found = {};
  enumerate().forEach(function(plugin) {
    if (spec.plugin && pluginId(plugin) !== spec.plugin) return;
    (plugin.sources || []).forEach(function(source) {
      if (source.category === spec.category && (source.items || []).indexOf(spec.item) !== -1) {
        found = source.properties || {};
      }
    });
  });
  return found;
}

function subscribeSlot(slot, spec) {
  var properties = [spec.property];
  if (spec.iconProperty && spec.iconProperty !== spec.property) properties.push(spec.iconProperty);
  // Timers: a countdown also needs to know when it is paused
  var declared = declaredProperties(spec);
  if (hasShape(declared[spec.property] || [], 'timestamp') && hasShape(declared.paused || [], 'boolean') &&
      properties.indexOf('paused') === -1) {
    properties.push('paused');
  }
  var request = {
    category: spec.category,
    item: spec.item,
    properties: properties,
    limit: 1,
    onData: function(envelope) { onData(slot, spec, envelope); },
    onError: function(err) { onError(slot, spec, err); }
  };
  if (spec.plugin) request.plugin = spec.plugin;
  if (spec.iconProperty) request.iconPixelSize = { w: iconSize(), h: iconSize() };
  try {
    subscriptions.push(Pebble.subscribeToSource(request));
    log('Slot ' + slot + ' subscribed to ' + spec.category + '/' + spec.item + '/' + spec.property);
  } catch (e) {
    log('Slot ' + slot + ' subscribe failed: ' + e.message);
    sendSlot(slot, '--', null);
  }
}

function stop() {
  subscriptions.forEach(function(subscription) {
    try { subscription.unsubscribe(); } catch (e) { /* already gone */ }
  });
  subscriptions = [];
  lastSent = [];
}

// (Re)subscribes every corner whose layout is INFO_TYPE_PLUGIN.
// `layouts` holds the four corner types (UL, UR, LL, LR).
function start(layouts, send) {
  sendFn = send;
  stop();
  if (!isSupported()) return;
  for (var slot = 0; slot < NUM_SLOTS; slot++) {
    if (layouts[slot] !== INFO_TYPE_PLUGIN) continue;
    var spec = loadSpec(slot);
    if (spec) {
      subscribeSlot(slot, spec);
    } else {
      sendSlot(slot, '--', null);
    }
  }
}

module.exports = {
  INFO_TYPE_PLUGIN: INFO_TYPE_PLUGIN,
  isPluginValue: isPluginValue,
  saveSpec: saveSpec,
  extendClayConfig: extendClayConfig,
  start: start,
  stop: stop
};
