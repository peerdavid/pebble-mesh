// Plugin corners: any of the four corners can show a value from a Pebble
// plugin (phone app 2.0+) instead of a built-in complication.
//
// The watch only knows "this corner shows plugin data" (INFO_TYPE_PLUGIN);
// which plugin source/property feeds it is kept here, on the phone. Each
// update is sent as one message per corner:
// - PLUGIN_SLOT: the corner (0-3)
// - PLUGIN_TEXT: the value (header line)
// - PLUGIN_SUB: a second, smaller line shown when there is no icon (event
//   title, stock name, timer phase, ...); empty = single line
// - PLUGIN_ENDS_AT: epoch seconds, 0 = none; the watch then shows a countdown
//   it updates itself every minute instead of PLUGIN_TEXT
// - PLUGIN_AT: epoch seconds, 0 = none; the moment PLUGIN_TEXT refers to
//   (e.g. "08:00" of an event's start). When it is not today, the watch puts
//   the day in front of the text ("Mon 08:00"); a clock time ("H:MM" or
//   "HH:MM") is shown in the watch's 12h/24h style ("8:00a" in 12h)
// - PLUGIN_NEXT_ENDS_AT / PLUGIN_NEXT_SUB: the entry after that (e.g. the
//   next calendar event), which the watch switches to on its own once the
//   first one is reached
// - when the icon changed, PLUGIN_ICON_WIDTH/HEIGHT/PALETTE/PIXELS/COLOR
//   (width 0 = no icon; COLOR 1 = keep the image's colors, 0 = monochrome
//   icon drawn in the text color)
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

// A property that can be drawn: the monochrome `icon` or the colored `image`
function hasPicture(shapes) {
  return hasShape(shapes, 'icon') || hasShape(shapes, 'image');
}

// --- Slot specs ---------------------------------------------------------
// A spec is what a settings option value encodes:
//   P|<plugin uuid>|<category>|<item>|<property>|<icon property>|<sub property>
// (icon and sub property may be empty)

function encodeSpec(spec) {
  return VALUE_PREFIX + [spec.plugin, spec.category, spec.item, spec.property,
                         spec.iconProperty || '', spec.subProperty || ''].join('|');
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
    iconProperty: parts[4] || '',
    subProperty: parts[5] || ''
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

// Properties that describe an entry, in order of preference: shown as the
// small second line below the value (e.g. the title of a calendar event)
var SUB_PROPERTIES = ['title', 'phase', 'name', 'summary', 'label', 'symbol'];

function subPropertyFor(properties, mainProperty) {
  for (var i = 0; i < SUB_PROPERTIES.length; i++) {
    var name = SUB_PROPERTIES[i];
    var shapes = properties[name] || [];
    if (name !== mainProperty && (hasShape(shapes, 'shortText') || hasShape(shapes, 'longText'))) {
      return name;
    }
  }
  return '';
}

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
        if (!sourceIcon && hasPicture(properties[name] || [])) sourceIcon = name;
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
              iconProperty: hasPicture(shapes) ? name : sourceIcon,
              subProperty: subPropertyFor(properties, name)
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
  // One decimal at most, none from 1000 on (corners fit about 7 characters)
  var text = (Math.abs(value) >= 1000 || value === Math.round(value))
    ? String(Math.round(value))
    : String(Math.round(value * 10) / 10);
  return text + (number.unit || '');
}

// Cuts `text` to at most `maxBytes` UTF-8 bytes (the watch's buffer size)
// without splitting a character
function clip(text, maxBytes) {
  text = String(text || '');
  var bytes = 0;
  for (var i = 0; i < text.length; i++) {
    var code = text.charCodeAt(i);
    var size = code < 0x80 ? 1 : code < 0x800 ? 2 : (code >= 0xD800 && code <= 0xDBFF) ? 4 : 3;
    if (bytes + size > maxBytes) return text.substring(0, i);
    bytes += size;
    if (size === 4) i++;  // surrogate pair
  }
  return text;
}

function textOf(payloads) {
  if (!payloads) return '';
  if (payloads.shortText && payloads.shortText.text) return payloads.shortText.text;
  if (payloads.longText && payloads.longText.text) return payloads.longText.text;
  return '';
}

function timestampOf(payloads) {
  var value = payloads && payloads.timestamp ? Number(payloads.timestamp.value) : NaN;
  return isFinite(value) && value > 0 ? Math.round(value) : 0;
}

function bytesOf(base64) {
  var binary = atob(base64);
  var bytes = [];
  for (var i = 0; i < binary.length; i++) bytes.push(binary.charCodeAt(i));
  return bytes;
}

// --- Subscriptions --------------------------------------------------------

// Color watches show the plugin's colored `image` when it has one; black &
// white watches (and plugins without an image) use the monochrome `icon`,
// which the watch draws in the theme's text color.
function isColorWatch() {
  var info = Pebble.getActiveWatchInfo && Pebble.getActiveWatchInfo();
  var platform = info && info.platform;
  return ['basalt', 'chalk', 'emery', 'gabbro'].indexOf(platform) !== -1;
}

function pictureOf(payloads) {
  if (isColorWatch() && payloads.image) return { bitmap: payloads.image, color: true };
  if (payloads.icon) return { bitmap: payloads.icon, color: false };
  return null;
}

// Must match PLUGIN_ICON_SIZE in src/c/plugin.c
function iconSize() {
  var info = Pebble.getActiveWatchInfo && Pebble.getActiveWatchInfo();
  var platform = info && info.platform;
  var large = platform === 'emery' || platform === 'gabbro';
  return large ? 36 : 28;
}

// Watch buffer sizes (see PluginMeta in src/c/plugin.c), minus the 0 byte
var TEXT_BYTES = 23;
var SUB_BYTES = 47;

// Sends only what changed since the last message for this slot. `value` is
// { text, sub, at, endsAt, nextEndsAt, nextSub }; `icon` is { bitmap, color }
// (see pictureOf), null for no icon, or undefined to leave the icon as is.
function sendSlot(slot, value, icon) {
  var last = lastSent[slot] || {};
  var message = { 'PLUGIN_SLOT': slot };
  var changed = false;
  var v = {
    text: clip(value.text || '--', TEXT_BYTES),
    sub: clip(value.sub, SUB_BYTES),
    at: value.at || 0,
    endsAt: value.endsAt || 0,
    nextEndsAt: value.nextEndsAt || 0,
    nextSub: clip(value.nextSub, SUB_BYTES)
  };
  var valueKey = JSON.stringify(v);

  if (valueKey !== last.valueKey) {
    message.PLUGIN_TEXT = v.text;
    message.PLUGIN_SUB = v.sub;
    message.PLUGIN_AT = v.at;
    message.PLUGIN_ENDS_AT = v.endsAt;
    message.PLUGIN_NEXT_ENDS_AT = v.nextEndsAt;
    message.PLUGIN_NEXT_SUB = v.nextSub;
    changed = true;
  }

  var iconKey = icon ? (icon.color ? 'c/' : 'm/') + icon.bitmap.pixels + '/' + icon.bitmap.palette : '';
  if (icon !== undefined && iconKey !== last.iconKey) {
    if (icon) {
      message.PLUGIN_ICON_WIDTH = icon.bitmap.width;
      message.PLUGIN_ICON_HEIGHT = icon.bitmap.height;
      message.PLUGIN_ICON_PALETTE = bytesOf(icon.bitmap.palette);
      message.PLUGIN_ICON_PIXELS = bytesOf(icon.bitmap.pixels);
      message.PLUGIN_ICON_COLOR = icon.color ? 1 : 0;
    } else {
      message.PLUGIN_ICON_WIDTH = 0;
    }
    changed = true;
  }

  if (!changed) return;
  lastSent[slot] = {
    valueKey: valueKey,
    iconKey: icon !== undefined ? iconKey : last.iconKey
  };
  // If the message is lost, forget what was "sent" so the next update (even
  // with the same value) is sent again instead of being skipped as unchanged.
  sendFn('plugin_' + slot, message, function() { lastSent[slot] = {}; });
}

function textValue(text) {
  return { text: text };
}

// A point in time (a timer's end, an event's start): the watch counts down to
// it on its own, so the corner stays exact between plugin refreshes. Of a
// list (calendar events) the next two upcoming entries are sent, so the
// watch can move on to the second one when the first is reached.
function countdownValue(spec, instances) {
  var first = (instances[0] && instances[0].properties) || {};
  var paused = first.paused && first.paused.boolean && first.paused.boolean.value;
  if (paused) {
    return { text: 'Paused', sub: textOf(first[spec.subProperty]) };
  }

  var now = Date.now() / 1000;
  var entries = instances.map(function(instance) {
    var properties = instance.properties || {};
    return { at: timestampOf(properties[spec.property]), sub: textOf(properties[spec.subProperty]) };
  }).filter(function(entry) { return entry.at > 0; });
  var upcoming = entries.filter(function(entry) { return entry.at > now; });
  upcoming.sort(function(a, b) { return a.at - b.at; });
  // Nothing ahead (e.g. a finished timer): show the first entry as reached
  if (upcoming.length === 0) upcoming = entries.slice(0, 1);
  if (upcoming.length === 0) return textValue('--');

  return {
    text: '--',
    sub: upcoming[0].sub,
    endsAt: upcoming[0].at,
    nextEndsAt: upcoming[1] ? upcoming[1].at : 0,
    nextSub: upcoming[1] ? upcoming[1].sub : ''
  };
}

function onData(slot, spec, envelope) {
  var instances = (envelope && envelope.instances) || [];
  var properties = (instances[0] && instances[0].properties) || {};
  var payloads = properties[spec.property] || {};
  var iconPayloads = spec.iconProperty ? (properties[spec.iconProperty] || {}) : {};
  var icon = pictureOf(iconPayloads);

  var number = payloads.numericValue;
  var text = (payloads.shortText && payloads.shortText.text) || (number ? formatNumber(number) : '');
  if (!text && payloads.timestamp) {
    sendSlot(slot, countdownValue(spec, instances), icon);
  } else {
    // A text that is also a point in time (a calendar event's start as
    // "08:00"): the watch adds the day when it is not today
    sendSlot(slot, {
      text: text,
      sub: textOf(properties[spec.subProperty]),
      at: payloads.shortText ? timestampOf(payloads) : 0
    }, icon);
  }
}

function onError(slot, spec, err) {
  var code = (err && err.code) || 'UNKNOWN';
  log(spec.category + '/' + spec.item + '/' + spec.property + ': ' + code);
  // Transient errors keep the last value on the watch.
  if (code === 'PERMISSION_DENIED') {
    sendSlot(slot, textValue('Allow?'), null);
  } else if (code === 'AUTH_REQUIRED') {
    sendSlot(slot, textValue('Login'), null);
  } else if (code === 'PLUGIN_UNAVAILABLE' || code === 'INVALID_REQUEST') {
    sendSlot(slot, textValue('--'), null);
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
  [spec.iconProperty, spec.subProperty].forEach(function(name) {
    if (name && properties.indexOf(name) === -1) properties.push(name);
  });
  // Countdowns: a list (calendar events) needs the next few entries, and a
  // timer needs to know when it is paused
  var declared = declaredProperties(spec);
  var isCountdown = hasShape(declared[spec.property] || [], 'timestamp') &&
                    !hasShape(declared[spec.property] || [], 'shortText') &&
                    !hasShape(declared[spec.property] || [], 'numericValue');
  if (isCountdown && hasShape(declared.paused || [], 'boolean') && properties.indexOf('paused') === -1) {
    properties.push('paused');
  }
  var request = {
    category: spec.category,
    item: spec.item,
    properties: properties,
    limit: isCountdown ? 5 : 1,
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
    sendSlot(slot, textValue('--'), null);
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
      sendSlot(slot, textValue('--'), null);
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
