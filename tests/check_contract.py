"""Compares the tables compiled into the plugin with integration/ROUTING_CONTRACT.json."""
import json, os, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
d = json.load(open(os.path.join(ROOT, 'integration', 'ROUTING_CONTRACT.json'), encoding='utf-8'))
src = '#include "%s/SectionRouting.h"\n#include <cstdio>\nusing namespace bbv;int main(){for(auto&s:sections){printf("S %%s",s.name);for(int i=0;i<s.count;++i)printf(" %%s",playerCode[size_t(s.players[size_t(i)])]);puts("");}for(int p=0;p<kPlayers;++p)for(int g=0;g<6;++g)printf("C %%s %%d %%d %%d\\n",playerCode[size_t(p)],p+1,g,ccFor(p,g));}' % ROOT
with tempfile.TemporaryDirectory() as t:
    open(t + '/a.cpp', 'w').write(src); subprocess.check_call(['g++', '-std=c++17', t + '/a.cpp', '-o', t + '/a'])
    lines = subprocess.check_output([t + '/a'], text=True).split('\n')
G = ['vibrato_depth', 'vibrato_rate', 'dynamic_pitch', 'breath_noise', 'growl', 'key_noise']
sec = [(l.split()[1], l.split()[2:]) for l in lines if l.startswith('S')]
ctl = {(x[1], int(x[2]), G[int(x[3])]): int(x[4]) for x in (l.split() for l in lines if l.startswith('C'))}
assert sec == [(k, v) for k, v in d['configurations_high_to_low'].items()], 'sections differ'
assert ctl == {(c['player'], c['note_channel'], c['group']): c['cc'] for c in d['controllers']}, 'controllers differ'
print('Contract OK: %d sections, %d controllers' % (len(sec), len(ctl)))
