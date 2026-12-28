#!/usr/bin/env python3
"""Static contract/metadata checks. This is not an RTL simulation."""
from pathlib import Path
import subprocess, sys, tomllib
root=Path(__file__).resolve().parents[1]
core=root/'cores/zx81'
read=lambda p:tomllib.loads(p.read_text())
c=read(core/'core.toml');d=read(core/'app/desc.toml');g=read(core/'app/gateware.toml');s=read(core/'app/sdk.toml')
assert c['name']==d['core']['name'] and c['short']==d['core']['id']==g['identity']['id']=='ZX81'
assert c['version']=='0.1.4'
assert d['core']['short_title']=='ZX80/ZX81'
assert d['video']['w']==320 and d['video']['h']==240 and d['video']['nbuf']==4
assert (core/'logo/icon.rgb565').stat().st_size==2048
for f in c['rtl']: assert (core/f).is_file(),f
assert not any(f.suffix.lower() in {'.rom','.mif','.rbf','.bit','.cor'} for f in core.rglob('*'))
p={f"{b['name']}.{q['name']}":q for b in g['block'] for q in b.get('property',[])}
for item in d['core_setting']:
    if 'reg_bind' not in item: continue
    b=item['reg_bind']; q=p[b['reg']]
    assert q['dir']=='rw' and (b['mask']<<b['shift']) < (1<<q['width'])
    assert len(item['values'])<=b['mask']+1
assert s['app']['name']==d['core']['hooks']
assert set(x['ext'] for x in d['filetype'])=={'.o','.80','.p','.81','.p81','.tzx','.col','.chr'}
for f in d['filetype']:
    if f['ext'] in {'.col','.chr'}: continue
    op='o' if f['ext'] in {'.o','.80'} else 'tzx' if f['ext']=='.tzx' else 'p'
    assert [x['label'] for x in f['action']]==['Inject and run','Mount as tape']
    assert [x['op'] for x in f['action']]==['zx81.run_'+op,'zx81.load_'+op]
    assert all(x['closes_menu'] for x in f['action'])
assert p['loader.auto_load']['offset']==17 and p['loader.auto_load']['dir']=='rw'
assert all('rtl/zx81_'+f+'.v' in c['rtl'] for f in ['autoload','keys','stereo','joystick'])
settings={x['key']:x for x in d['core_setting']}
assert settings['Joystick']['group']=='input' and settings['Joystick']['default']==0
assert settings['Joystick ports']['values']==['Normal','Swapped'] and settings['Joystick ports']['group']=='input'
assert settings['Pad map']['apply']=='pad.set_map'
assert settings['Stereo mix']['group']=='audio' and settings['Stereo mix']['default']==3
assert settings['QS CHRS']['label']=='Quicksilva Character Board'
assert d['pad']['regs']==['loader.pad1','loader.pad2']
assert all(p['loader.pad'+n]['width']==16 and p['loader.pad'+n]['dir']=='rw' for n in ['1','2'])
assert d['core']['service_op']=='pad.poll'
assert any(x['name']=='pad' for x in s['library'])
assert all(any(t['op']=='menu.pad_map_'+n and t['group']=='input' for t in d['task']) for n in ['1','2'])
assert len(d['filetype'])==8 and sum(len(f['action']) for f in d['filetype'])==14
assert settings['CHR$128/UDG']['lock_state']=='zx81.udg_lock'
assert settings['QS CHRS']['lock_state']=='zx81.qs_lock'
# Both options remain in the original settings sequence regardless of lock.
for key in ['CHR$128/UDG','QS CHRS']:
    assert 'show_state' not in settings[key]
assert list(settings).index('CHR$128/UDG')==list(settings).index('Low RAM')+1
assert list(settings).index('QS CHRS')==list(settings).index('CHROMA80')+1
assert not any(n.get('label') in ['CHR$128/UDG','Quicksilva Character Board'] for n in d.get('node',[]))
assert 'prepare_sdk.py' in (root/'tools/pack_core.sh').read_text()

v=(core/'layer2_zx81.v').read_text()
assert '.ID(32\'h3138585A)' in v and '.COLS(320), .LINES(240)' in v
assert 'keyboard.sv' not in c['rtl'] and 'zx8x.mif' not in str(c)
subprocess.run([sys.executable,str(root/'tools/layer2_ports.py'),'check','zx81'],cwd=root,check=True)
subprocess.run([sys.executable,str(root/'tools/trx64cfg.py'),'check'],cwd=root,check=True)
for f in [core/'build.sh',core/'pack.sh',root/'tools/pack_core.sh']:
    subprocess.run(['bash','-n',str(f)],check=True)
print('PASS: manifest, 247-port contract, filetype/action ordering, register bindings, source paths, icon, shell syntax and ROM exclusion')
