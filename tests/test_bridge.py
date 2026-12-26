"""Runs the real bridge scripts against a mock of FL Studio's channels/plugins modules."""
import contextlib, importlib.util, io, json, os, sys, types, unittest
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CONTRACT = json.load(open(os.path.join(ROOT, 'integration', 'ROUTING_CONTRACT.json'), encoding='utf-8'))
V3 = os.path.join(ROOT, 'integration', 'device_BigBandBridgeTest_v3_REFERENCE.py')
V4 = os.path.join(ROOT, 'integration', 'BBV_Bridge_v4', 'device_BigBandBridge_v4.py')
LABEL = {c['cc']: c['surface_label'] for c in CONTRACT['controllers']}

class FL:
    def __init__(self, labels, name='BBV MIDI TEST', plugin='Patcher'):
        self.ch = [['Kick', 'FPC', ['Volume']], [name, plugin, ['Macro 1'] + ['Surface - %d. %s' % (i + 1, l) for i, l in enumerate(labels)] + ['Mix level']]]
        self.writes = []
    def modules(self):
        c, p = types.ModuleType('channels'), types.ModuleType('plugins')
        c.channelCount = lambda: len(self.ch)
        c.getChannelName = lambda i: self.ch[i][0]
        p.isValid = lambda i: i < len(self.ch)
        p.getPluginName = lambda i: self.ch[i][1]
        p.getParamCount = lambda i: len(self.ch[i][2])
        p.getParamName = lambda k, i: self.ch[i][2][k]
        p.setParamValue = lambda v, k, i: self.writes.append((i, self.ch[i][2][k], v))
        p.getParamValue = lambda k, i: self.writes[-1][2] if self.writes else 0.0
        return c, p

class Event:
    def __init__(self, cc, value=64, status=0xB0): self.status, self.data1, self.data2, self.handled = status, cc, value, False

class Clock(types.ModuleType):
    now = 100.0
    def monotonic(self): return self.now

def load(path, fl):
    sys.modules['channels'], sys.modules['plugins'] = fl.modules()
    spec = importlib.util.spec_from_file_location('bridge_under_test', path); m = importlib.util.module_from_spec(spec)
    with contextlib.redirect_stdout(io.StringIO()): spec.loader.exec_module(m); m.time = Clock('time'); m.OnInit()
    return m

def send(m, *a, **k):
    e = Event(*a, **k); out = io.StringIO()
    with contextlib.redirect_stdout(out): m.OnMidiMsg(e)
    return e, out.getvalue()

ALL = [LABEL[c] for c in sorted(LABEL)]

class Bridge(unittest.TestCase):
    def setUp(self): sys.dont_write_bytecode = True
    def test_all_42_write_only_their_own_control(self):
        fl = FL(ALL); m = load(V4, fl)
        self.assertEqual(sorted(m.MAP), list(range(20, 62)))
        for cc in range(20, 62):
            for value in (0, 1, 64, 127):
                fl.writes.clear(); e, _ = send(m, cc, value)
                self.assertTrue(e.handled); self.assertEqual(len(fl.writes), 1)
                ch, name, v = fl.writes[0]
                self.assertEqual((ch, name.split('. ', 1)[1]), (1, LABEL[cc])); self.assertAlmostEqual(v, value / 127)
    def test_aliases_never_shared(self):
        m = load(V4, FL(ALL)); seen = {}
        for cc, names in m.MAP.items():
            for n in names: self.assertNotIn(n, seen); seen[n] = cc
    def test_cc20_43_identical_to_v3(self):
        a, b = load(V3, FL(ALL)), load(V4, FL(ALL))
        self.assertEqual({c: a.MAP[c] for c in range(20, 44)}, {c: b.MAP[c] for c in range(20, 44)})
        f, g = FL(ALL[:24]), FL(ALL[:24]); a, b = load(V3, f), load(V4, g)
        for cc in range(20, 44): send(a, cc, cc); send(b, cc, cc)
        self.assertEqual(f.writes, g.writes); self.assertEqual(len(f.writes), 24)
    def test_old_four_sax_patcher(self):
        fl = FL(ALL[:24]); m = load(V4, fl); _, text = send(m, 20)
        self.assertIn('mapped 24 / 42', text); self.assertIn('CC44', text); fl.writes.clear()
        for cc in range(44, 62): send(m, cc)
        self.assertEqual(fl.writes, [])
    def test_other_messages_untouched(self):
        fl = FL(ALL); m = load(V4, fl)
        for e in ((19,), (62,), (1,), (11,), (2,), (64,), (20, 5, 0xB1), (20, 5, 0x90), (20, 5, 0xE0)):
            ev, _ = send(m, *e); self.assertFalse(ev.handled)
        self.assertEqual(fl.writes, [])
    def test_wrong_absent_or_duplicate_target(self):
        for fl in (FL(ALL, name='BBV ORIGINAL'), FL(ALL, plugin='SWAM Alto Sax')):
            ev, _ = send(load(V4, fl), 30); self.assertFalse(ev.handled); self.assertEqual(fl.writes, [])
        fl = FL(ALL); fl.ch.append(list(fl.ch[1])); ev, text = send(load(V4, fl), 30)
        self.assertFalse(ev.handled); self.assertEqual(fl.writes, []); self.assertIn('exactly one', text)
    def test_ambiguous_label_is_never_written(self):
        fl = FL(ALL + ['AltoSax2 -- Vib Depth']); m = load(V4, fl); _, text = send(m, 44)
        self.assertEqual(fl.writes, []); self.assertIn('AMBIGUOUS (not written): CC44', text); send(m, 45); self.assertEqual(len(fl.writes), 1)
    def test_spacing_and_punctuation(self):
        fl = FL([l.replace(' - ', '-').upper() for l in ALL]); m = load(V4, fl)
        for cc in range(20, 62): send(m, cc)
        self.assertEqual(len(fl.writes), 42)
    def test_reload_rename_delete_reorder(self):
        fl = FL(ALL); m = load(V4, fl); send(m, 61); self.assertEqual(len(fl.writes), 1)
        fl.ch[1][0] = 'something else'; ev, _ = send(m, 61); self.assertFalse(ev.handled and len(fl.writes) > 1); self.assertEqual(len(fl.writes), 1)
        fl.ch[1][0] = 'BBV MIDI TEST'; m.OnDirtyChannel(1, 3); send(m, 61); self.assertEqual(len(fl.writes), 2)
        fl.ch.insert(0, ['Snare', 'FPC', ['Volume']]); m.OnDirtyChannel(0, 0); send(m, 61); self.assertEqual(fl.writes[-1][:2], (2, 'Surface - 42. ' + LABEL[61]))
        fl.ch[2][2].reverse(); n = len(fl.writes); send(m, 61); send(m, 61); self.assertTrue(all(w[1].endswith(LABEL[61]) for w in fl.writes[n:])); self.assertGreater(len(fl.writes), n)
        del fl.ch[2]; n = len(fl.writes); send(m, 61); send(m, 61); self.assertEqual(len(fl.writes), n)
        fl2 = FL(ALL); fl.ch = fl2.ch; m.OnProjectLoad(0); send(m, 61); self.assertEqual(len(fl.writes), n); m.OnProjectLoad(100); send(m, 61); self.assertEqual(len(fl.writes), n + 1)
    def test_v3_reference_file_unchanged(self):
        import hashlib
        sums = dict(reversed(l.split(None, 1)) for l in open(os.path.join(ROOT, 'handoff', 'SHA256SUMS.txt'), encoding='utf-8').read().splitlines() if l.strip())
        self.assertEqual(hashlib.sha256(open(V3, 'rb').read()).hexdigest(), sums['integration/device_BigBandBridgeTest_v3_REFERENCE.py'])

if __name__ == '__main__': unittest.main(verbosity=2)
