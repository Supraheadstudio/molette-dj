# Molette DJ, by White Ritual (Ricardo Gomes) - https://www.whiteritual.fr/ - MIT licence
# Dessine une page de TUI.json avec un état écrit par regie.cpp. python3 essais/vue.py platines 0 sortie.png
import json,sys,os,math
from PIL import Image,ImageDraw,ImageFont
I=os.path.dirname(os.path.abspath(__file__))+'/..';S=I+('/skins_fr/' if len(sys.argv)>4 and sys.argv[4]=='fr' else '/skins/');et=[l.rstrip('\n').split('\t') for l in open(f'/tmp/etat_{sys.argv[1]}.txt')];val=[float(e[0]) for e in et];txt=[e[1] for e in et]
T=json.load(open(S+'TUI.json'))['pageData']['tabs'][int(sys.argv[2])]['componentDefinition']['componentsData'];im=Image.new('RGBA',(1280,628),'#101012');cache={}
def ph(h):
    if h.startswith('ResetOnGestureEnd/'):h=h[18:]
    return int(h.split()[-1])
def vis(h):
    if h.startswith('IndexedEnabling/'):_,i,k,q=h.split('/',3);return round(val[ph(q)]*(int(k)-1))==int(i)
    return True
def op(f):
    if f not in cache:cache[f]=Image.open(S+f).convert('RGBA')
    return cache[f]
for e in T:
    b=e['bounds'];x,y,w,h=map(float,b['bounds'].split());c=e['componentData'];d=c['data']
    if not all(vis(q) for q in b.get('additionalInvalidatingHandles',[])):continue
    pose=lambda q,x,y:im.alpha_composite(q,(round(x),round(y))) if x>=0 and y>=0 and q.width+round(x)<=1280 and q.height+round(y)<=628 else print('déborde',c['name'],x,y,q.size)
    if c['type']=='Image' and d['imageType']=='Regular':
        q=op(d['image']);pose(q.crop((0,0,min(q.width,int(w)),min(q.height,int(h)))),x,y)
    elif c['type'] in('Image','Knob'):
        f=op(d.get('image') or d['filmStrip']);n=d['numFrames'];k=round(val[ph(d['handleName'])]*(n-1));hh=f.height/n;assert hh==int(hh),d;pose(f.crop((0,int(k*hh),f.width,int((k+1)*hh))).resize((int(w),int(h))),x,y)
    elif c['type']=='Button':
        n=max(2,d['numButtonsInGroup']);q=op(d['onImage'] if round(val[ph(d['handleName'])]*(n-1))==d['buttonId'] else d['offImage'])
        if q.width>8:pose(q,x+(w-q.width)/2,y+(h-q.height)/2);assert q.width<=w+1 and q.height<=h+1,(c['name'],q.size,w,h)
    elif c['type']=='Slider':
        v=val[ph(d['handleName'])];r=d['revealedImage'];t=op(d['thumbImage']);V=d['direction']=='Vertical'
        if r:q=op(r);pose(q.crop((0,0,max(1,int(w*v)),q.height)),x,y)
        pose(t,x+(w-t.width)/2 if V else x+(w-t.width)*v,y+(h-t.height)*(1-v) if V else y+(h-t.height)/2)
    elif c['type']=='Label':
        s=d['textStyle'];z=ImageFont.truetype(I+'/../../tools/fonts/TitilliumWeb-%s.ttf'%s['font']['style'],round(s['font']['height']*.76));t=txt[ph(d['handleName'])];j=s['justification']
        if z.getlength(t)>w:
            while t and z.getlength(t+'…')>w:t=t[:-1]
            t+='…'
        a='m' if 'horiz' in j else 'r' if 'right' in j else 'l';ImageDraw.Draw(im).text((x+(w/2 if a=='m' else w if a=='r' else 0),y+h/2),t,font=z,fill='#'+s['colour'][2:],anchor=a+'m')
im.convert('RGB').save(sys.argv[3])
