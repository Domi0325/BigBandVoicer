# name=Big Band Bridge v4 (42 CC)
# Big Band MIDI Bridge v4 - v3 behaviour, extended from 24 to 42 controls.
# CC20..43 are exactly the v3 mapping. CC44..61 add Alto 2, Alto 3 and Soprano.
# Assign EITHER v3 OR v4 to the bigband input, never both.
import channels
import plugins
import re
import time

TARGET = 'BBV MIDI TEST'
# The script is assigned to the bigband input device in FL MIDI settings.
# Incoming MIDI channel 1 is encoded as status 0xB0.
PLAYERS = (
    ('Alto', ('altosax', 'alto')),
    ('Tenor 1', ('tenorsax1', 'tenor1')),
    ('Tenor 2', ('tenorsax2', 'tenor2')),
    ('Baritone', ('braisax', 'barisax', 'baritone', 'bari', 'baritonesax')),
)
# Added in v4. Three players per group, CC44 + 3 * group + player.
NEW_PLAYERS = (
    ('Alto 2', ('altosax2', 'alto2')),
    ('Alto 3', ('altosax3', 'alto3')),
    ('Soprano', ('sopranosax1', 'sopranosax', 'soprano1', 'soprano')),
)
GROUPS = (
    (20, 'Vibrato Depth', ('vibdepth', 'vibratodepth')),
    (24, 'Vibrato Rate', ('vibrate', 'vibratorate')),
    (28, 'Dynamic Pitch', ('dynpitch', 'dynamicpitch')),
    (32, 'Breath Noise', ('breathnoise',)),
    (36, 'Growl', ('growl',)),
    (40, 'Key Noise', ('keynoise',)),
)

def norm(s):
    return re.sub(r'[^a-z0-9]', '', s.lower())

def surface_name(s):
    m = re.match(r'^\s*surface\s*-\s*\d+\.\s*(.+)$', s, re.I)
    return norm(m.group(1)) if m else None

MAP = {}
LABELS = {}
for base, label, suffixes in GROUPS:
    for j, (player, prefixes) in enumerate(PLAYERS):
        cc = base + j
        MAP[cc] = {p + s for p in prefixes for s in suffixes}
        LABELS[cc] = player + ' / ' + label
    for j, (player, prefixes) in enumerate(NEW_PLAYERS):
        cc = 44 + 3 * ((base - 20) // 4) + j
        MAP[cc] = {p + s for p in prefixes for s in suffixes}
        LABELS[cc] = player + ' / ' + label
# User's current Surface calls its green Dynamic Pitch control "tenorsax2 26".
# This alias is based on its displayed position; verify the SWAM cable separately.
MAP[30].add('tenorsax226')

_target = None
_params = {}
_last_scan = -1e9
_dirty = True
_signature = None
_seen = set()
_last_values = {}
_error = None
_loading = False


def invalidate():
    global _dirty, _target, _params, _last_values, _seen
    _dirty = True
    _target = None
    _params = {}
    _last_values = {}
    _seen = set()


def OnInit():
    invalidate()
    print('BBV bridge v4 ready - CC20..61, channel 1; target: ' + TARGET)


def OnProjectLoad(status):
    global _loading, _signature
    _loading = (status == 0)
    _signature = None
    invalidate()


def OnDirtyChannel(index, flag):
    # New, delete, replace or rename. Do not invalidate on channel selection.
    if flag in (0, 1, 2, 3):
        invalidate()


def scan():
    global _target, _params, _last_scan, _dirty, _signature, _last_values
    _last_scan = time.monotonic()
    _dirty = False
    matches = [i for i in range(channels.channelCount())
               if channels.getChannelName(i).strip().upper() == TARGET
               and plugins.isValid(i)
               and 'patcher' in plugins.getPluginName(i).lower()]
    found = {}
    ambiguous = []
    target = matches[0] if len(matches) == 1 else None
    if target is not None:
        names = {}
        for p in range(plugins.getParamCount(target)):
            raw = plugins.getParamName(p, target)
            n = surface_name(raw)
            if n:
                names.setdefault(n, []).append((p, raw))
        for cc, aliases in MAP.items():
            hits = [entry for n in aliases for entry in names.get(n, [])]
            if len(hits) == 1:
                found[cc] = hits[0]
            elif hits:
                ambiguous.append(cc)
    signature = (tuple(matches), tuple(sorted(found.items())))
    if signature != _signature:
        _signature = signature
        _last_values = {}
        if target is None:
            print('BBV: expected exactly one named Patcher; found', matches, '- passing MIDI through')
        else:
            print('BBV: target channel', target, '- mapped', len(found), '/ 42')
            for cc in sorted(found):
                print('CC%d -> %s [index %d]' % (cc, found[cc][1], found[cc][0]))
            for title, ccs in (('missing', [c for c in sorted(MAP) if c not in found and c not in ambiguous]),
                               ('AMBIGUOUS (not written)', sorted(ambiguous))):
                print('BBV ' + title + ':', ', '.join('CC%d %s' % (cc, LABELS[cc]) for cc in ccs) or 'none')
    _target, _params = target, found


def OnMidiMsg(event):
    global _error
    if event.status != 0xB0 or event.data1 not in MAP or _loading:
        return
    cc = event.data1
    try:
        # Re-scan on first message, after channel changes, or periodically for missing controls.
        if _dirty or ((_target is None or cc not in _params) and time.monotonic() - _last_scan >= 5.0):
            scan()
        if _target is None:
            return  # original projects without the test name keep their normal MIDI links
        i = _target
        if (not plugins.isValid(i) or channels.getChannelName(i).strip().upper() != TARGET
                or 'patcher' not in plugins.getPluginName(i).lower()):
            invalidate()
            return
        # Consume reserved CCs only in the explicitly named test Patcher project.
        event.handled = True
        if cc not in _params:
            return
        p, raw = _params[cc]
        if plugins.getParamName(p, i) != raw:
            invalidate()
            return
        v = max(0, min(127, event.data2))
        # Write every received message, even if its value equals the previous CC;
        # this preserves the original working v2 behavior after manual movement.
        plugins.setParamValue(v / 127.0, p, i)
        if cc not in _seen:
            _seen.add(cc)
            print('APPLIED CC%d -> %s value=%d readback=%.3f' % (cc, LABELS[cc], v, plugins.getParamValue(p, i)))
        _error = None
    except Exception as exc:
        msg = str(exc)
        if msg != _error:
            print('BBV ERROR:', msg)
            _error = msg
