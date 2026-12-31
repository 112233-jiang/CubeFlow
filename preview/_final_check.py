import sys, time
sys.path[:0] = ['scripts', 'preview']
from sim_http import jrequest
from decode_cube import decode
from verify_midframes import build, visible_view
from verify_midframes import save_shot
st = build()
def shot(name):
    time.sleep(0.5)
    save_shot('preview/final_' + name + '.png')
    return decode('preview/final_' + name + '.png')
def nodes():
    return {n.get('id'): n for n in __import__('verify_midframes').walk(jrequest('/state').get('root', {}))}
jrequest('/tap', {'id':'cv_rst_hit','holdMs':30})
print('reset view0', shot('reset') == visible_view(st,0))
for i in range(1,9):
    jrequest('/drag', {'from':{'x':170,'y':230},'to':{'x':250,'y':230},'durationMs':320})
    got=shot('drag%d'%i); want=visible_view(st,i%4)
    print('right drag',i,'-> view',i%4,'OK' if got==want else 'FAIL')
jrequest('/drag', {'from':{'x':200,'y':180},'to':{'x':200,'y':250},'durationMs':320})
print('vertical drag stays view0', shot('vertical') == visible_view(st,0))
r=jrequest('/tap', {'id':'cv_scr_hit','holdMs':30})
print('scramble accepted', r.get('ok'))
# Scramble is 14 x 105ms; allow room for GUI scheduling, then snapshot.
time.sleep(4.0)
print('scramble step label', nodes().get('cv_step',{}).get('text'))
scr=shot('scramble')
print('scramble differs from solved', scr != visible_view(st,0))
jrequest('/tap', {'id':'cv_rst_hit','holdMs':30})
print('reset solved view0', shot('reset2') == visible_view(st,0), nodes().get('cv_step',{}).get('text'))
