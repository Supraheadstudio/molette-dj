# Molette DJ, by White Ritual (Ricardo Gomes) - https://www.whiteritual.fr/ - MIT licence
# Dessine l'écran de Molette DJ pour la MPC : images, TUI.json, Q-Links.json, vignettes. python3 ecran.py
import json,math,os,re,shutil,sys
from PIL import Image,ImageDraw,ImageFont
import numpy as np
ICI=os.path.dirname(os.path.abspath(__file__));SDK=os.path.dirname(os.path.dirname(ICI));EN=len(sys.argv)<2 or sys.argv[1]!='fr';OUT=ICI+('/skins' if EN else '/skins_fr');shutil.rmtree(OUT,ignore_errors=True);os.makedirs(OUT)
FP={400:'Regular',600:'SemiBold',700:'Bold',900:'Black'};S=4
FOND,BLOC,CREUX,TOUCHE,TRAIT,W,MU='#101012','#1B1B1E','#0A0A0B','#2A2A2F','#38383F','#F2F1F6','#A9A6B8';C=('#A06BFF','#25C9C0');MOY=('#CDB2FF','#94ECE6');JAUNE,ROUGE,NOIR='#FFD24A','#FF5A4D','#0B0B0C'
# numéros des paramètres : relus dans le code, pour ne jamais se décaler
src=open(ICI+'/src/regie.hpp').read()
def enum(n):
    m=re.search(r'enum '+n+r' \{(.*?)\};',src,re.S).group(1);o={};k=-1
    for e in m.replace('\n',' ').split(','):
        e=e.strip()
        if not e:continue
        if '=' in e:a,b=[x.strip() for x in e.split('=')];k=int(b);o[a]=k
        else:k+=1;o[e]=k
    return o
G,D,T,K=enum('G'),enum('D'),enum('T'),enum('K');COL,LIG,SRC,HAUT=64,8,8,25
D0=G['NG'];LU=D0+2*D['ND'];ETA=LU+16;ON=ETA+LIG;TX=ON+2*COL;TL=TX+2*T['NTD'];TG=TL+5*LIG;TNB=TG+SRC;TMS=TNB+1;TPN=TMS+1
P=lambda n:f'Parameter {n}'
g=lambda n:P(G[n]);p=lambda d,n:P(D0+d*D['ND']+D[n]);x_=lambda d,n:P(TX+d*T['NTD']+T[n])
# ---- dessin
def toile(w,h,c=(0,0,0,0)):return Image.new('RGBA',(int(w*S),int(h*S)),c)
def fin(im,n,q=S):im=im.resize((round(im.width/q),round(im.height/q)),Image.LANCZOS);im.save(f'{OUT}/{n}');return n
def police(w,h):return ImageFont.truetype(f'{SDK}/tools/fonts/TitilliumWeb-{FP[w]}.ttf',int(h*S*.76))
def rr(d,b,r,**k):
    if 'width' in k:k['width']=int(k['width']*S)
    d.rounded_rectangle([v*S for v in b],r*S,**k)
TR={'Casque':'Cue','Casque : mix':'Cue mix','DOSSIERS':'FOLDERS','TITRE':'TITLE','ARTISTE':'ARTIST','TON':'KEY','DURÉE':'TIME','Titre':'Title','Artiste':'Artist','Tonalité':'Key','Relire':'Rescan','Charger A':'Load A','Charger B':'Load B','Aigus':'High','Médiums':'Mid','Graves':'Low','Filtre':'Filter','Effet':'Effect','Salle':'Master','A  Platines':'A  Decks','B  Repères':'B  Hot cues','C  Roulés':'C  Rolls','D  Effets':'D  Effects','Effacer un repère':'Clear a hot cue','Effet : intensité':'Effect amount','La pression sur le pad':'Press the pad harder','renforce l’effet.':'for more effect.','À gauche la platine A,':'Deck A on the left,','à droite la platine B.':'deck B on the right.','Bague de la molette':'Wheel ring','Pousser':'Nudge','Plage du tempo':'Tempo range','Doux':'Smooth','Franc':'Sharp','Sortie':'Output','Stéréo':'Stereo','Casque G, salle D':'Cue L, master R','Pads de la MPC':'MPC pads','Lumière des pads':'Pad lights','Non':'Off','Oui':'On','Platine A':'Deck A','Platine B':'Deck B','Note fixe':'Key lock','Calé':'Quantize','Glisse':'Slip','Grille':'Grid','Note −':'Key −','Note +':'Key +','1er temps ici':'Downbeat','PLATINES':'DECKS','MORCEAUX':'TRACKS','MIXAGE':'MIXER','PADS':'PADS','RÉGLAGES':'SETTINGS','À PROPOS':'ABOUT'}
L=lambda t:TR.get(t,t) if EN else t
def tx(d,x,y,t,h,c,w=600,a='mm'):
    t=L(t)
    d.text((x*S,y*S),t,font=police(w,h),fill=c,anchor=a)
def pol(d,x,y,q,c):d.polygon([((x+a)*S,(y+b)*S) for a,b in q],fill=c)
def iplay(d,x,y,c,k=1):pol(d,x-11*k,y,[(-9*k,-10*k),(7*k,0),(-9*k,10*k)],c);[rr(d,(x+a*k,y-10*k,x+(a+5)*k,y+10*k),1,fill=c) for a in(4,12)]
def fleches(d,x,y,c,s=1,k=1):
    for a in(-11,1):pol(d,x,y,[(s*a*k,-9*k),(s*(a+11)*k,0),(s*a*k,9*k)] if s>0 else [(-a*k,-9*k),(-(a+11)*k,0),(-a*k,9*k)],c)
def melange(a,b,t):
    a,b=[[int(c[i:i+2],16) for i in(1,3,5)] for c in(a,b)];return '#%02x%02x%02x'%tuple(round(u+(v-u)*t) for u,v in zip(a,b))
def btn(n,w,h,f,c=None):
    """un bouton : au repos et allumé"""
    for on in(0,1):
        im=toile(w,h);d=ImageDraw.Draw(im);rr(d,(1,1,w-1,h-1),min(10,h/3),fill=(c or W) if on else TOUCHE);f(d,w/2,h/2,NOIR if on else W);fin(im,f'{n}{on}.png')
mot=lambda t,h=24,w=600:lambda d,x,y,c:tx(d,x,y-1,t,h,c,w)
Image.new('RGBA',(8,8),(0,0,0,0)).save(f'{OUT}/vide.png');Image.new('RGBA',(8,16),(0,0,0,0)).save(f'{OUT}/vide2.png')
def teinte(n,w,c):
    """le logo du groupe, à la taille et à la couleur voulues"""
    q=Image.open(f'{ICI}/art/{n}_white_ritual.png').getchannel('A');q=q.resize((w,round(q.height*w/q.width)),Image.LANCZOS);z=Image.new('RGBA',q.size,c);z.putalpha(q);return z
# ---- éléments
def ent(nom,typ,data,b,c=(),foc='No',vis='Always',rem=()):
    q={"version":2 if c else 1,"acceptsHWFocus":foc,"showWhenDataModelInvalid":"Show","whenVisible":vis,"boundsType":"Absolute","bounds":' '.join(f'{v:g}' for v in b)}
    if c:q["additionalInvalidatingHandles"]=list(c)
    return{"version":2,"componentData":{"version":1,"name":nom,"type":typ,"data":data},"handle remapping":{"version":1,"map":[{"key":a,"value":z} for a,z in rem]},"bounds":q}
def img(f,b,c=()):return ent(f[:-4],'Image',{"version":2,"imageType":"Regular","colour":"0","image":f},b,c)
def film(f,k,h,b,c=()):return ent(f[:-4],'Image',{"version":2,"imageType":"FilmStrip","colour":"0","image":f,"numFrames":k,"handleName":h},b,c)
def lab(h,b,ht=26,col=W,st='SemiBold',j='left',c=()):return ent('texte','Label',{"version":1,"textStyle":{"version":1,"font":{"version":1,"name":"Titillium Web","style":st,"height":float(ht)},"colour":'ff'+col[1:].lower(),"justification":f"{j} verticallyCentred","case":"Original"},"type":"Value","handleName":h},b,c)
def bou(n,h,b,c=(),i=1,gr=1,nom=None):return ent(nom or n,'Button',{"version":2,"onImage":n+'1.png' if n else 'vide.png',"offImage":n+'0.png' if n else 'vide.png',"buttonId":i,"numButtonsInGroup":gr,"handleName":h,"gestureBehaviour":"Instant"},b,c)
def cmd(k,b,n='',c=()):return ent(f'commande {k}','Button',{"version":2,"onImage":n+'1.png' if n else 'vide.png',"offImage":n+'0.png' if n else 'vide.png',"buttonId":k,"numButtonsInGroup":64,"handleName":g('CMD'),"gestureBehaviour":"Instant"},b,c)
def pot(f,n,h,b,foc='Yes'):return ent(f[:-4],'Knob',{"version":3,"knobType":"FilmStrip","filmStrip":f,"numFrames":n,"invert":False,"dragOrientation":"Vertical","handleName":h},b,(),foc)
def curseur(h,b,cap,s='Horizontal',rev='',typ='Normal',foc='Yes',c=()):return ent('curseur','Slider',{"version":4,"sliderType":"TrackAndThumb","direction":s,"thumbImage":cap,"thumbTrackVisible":False,"revealedImage":rev,"revealType":typ,"handleName":h},b,c,foc)
def xy(a,b_,b):return ent('doigt','XYPad',{"version":1,"xPositionHandle":"ResetOnGestureEnd/"+a,"yPositionHandle":"ResetOnGestureEnd/"+b_,"image":"vide.png"},b,(),'Yes')
si=lambda h,i,k:f'IndexedEnabling/{i}/{k}/{h}'
def page(n,blocs,f=None):
    im=toile(1280,628,FOND);d=ImageDraw.Draw(im)
    for b in blocs:rr(d,b,14,fill=BLOC)
    if f:f(d)
    fin(im.convert('RGB'),n+'.png');return img(n+'.png',(0,0,1280,628))
bandeau=[img('message.png',(290,560,700,56),[si(g('MSG'),1,2)]),lab(P(TMS),(306,560,668,56),25,NOIR,'Bold','horizontallyCentred',[si(g('MSG'),1,2)])]
im=toile(700,56);rr(ImageDraw.Draw(im),(0,0,700,56),12,fill=W);fin(im,'message.png')
# ---- pièces communes
for d_ in(0,1): # une colonne de l'onde : 4 teintes x 25 hauteurs ; A monte, B descend
    o=[]
    for c in(C[d_],MOY[d_],'#FFFFFF',JAUNE):
        for h in range(HAUT):
            a=np.zeros((76,19,4),'uint8');v=round(h/(HAUT-1)*74);r=[int(c[i:i+2],16) for i in(1,3,5)]
            if v:a[(76-v if d_==0 else 0):(76 if d_==0 else v),1:18]=r+[255]
            o.append(a)
    Image.fromarray(np.concatenate(o)).save(f'{OUT}/onde{d_}.png')
def cap(n,w,h,vert):
    im=toile(w,h);d=ImageDraw.Draw(im);rr(d,(1,1,w-1,h-1),6,fill='#E9E8EE');rr(d,(4,h/2-1.5,w-4,h/2+1.5) if vert else (w/2-1.5,4,w/2+1.5,h-4),1,fill='#111113');fin(im,n)
cap('cap_h.png',30,48,0);cap('cap_v.png',56,30,1);cap('cap_x.png',40,60,0)
im=toile(4,154);rr(ImageDraw.Draw(im),(0,0,4,154),1,fill=ROUGE);fin(im,'tete.png');im=toile(4,40);rr(ImageDraw.Draw(im),(0,0,4,40),1,fill='#FFFFFF');fin(im,'aig.png')
for d_ in(0,1):im=toile(276,40);rr(ImageDraw.Draw(im),(0,8,276,32),6,fill=melange(C[d_],CREUX,.35));fin(im,f'passe{d_}.png')
def molette():
    R=332;q=R/2;im=toile(R,R);d=ImageDraw.Draw(im);e=lambda r,c:d.ellipse([(q-r)*S,(q-r)*S,(q+r)*S,(q+r)*S],fill=c);e(165,TRAIT);e(163,'#000000');e(156,'#ECEBF0');e(66,'#16161A');n='#55535F'
    fleches(d,q-108,q,n,-1,1.25);fleches(d,q+108,q,n,1,1.25);fin(im,'molette.png')
    for d_ in(0,1):
        for on in(0,1):
            im=toile(92,52);d=ImageDraw.Draw(im)
            if on:rr(d,(2,3,90,49),23,fill=C[d_])
            tx(d,46,25,'CUE',28,NOIR if on else n,700);fin(im,f'cue{d_}{on}.png');im=toile(92,52);d=ImageDraw.Draw(im)
            if on:rr(d,(2,3,90,49),23,fill=C[d_])
            iplay(d,46,26,NOIR if on else n,1.15);fin(im,f'play{d_}{on}.png')
        o=[]
        for i in range(24):
            im=toile(R,R);d=ImageDraw.Draw(im);a=i*math.pi/12;d.line([((q+r*math.sin(a))*S,(q-r*math.cos(a))*S) for r in(140,153)],fill=C[d_],width=6*S);o.append(np.asarray(im.resize((R,R),Image.LANCZOS)))
        Image.fromarray(np.concatenate(o)).save(f'{OUT}/trait{d_}.png')
        im=teinte('sigle',72,C[d_]);im.save(f'{OUT}/sigle{d_}.png')
        im=toile(44,44);d=ImageDraw.Draw(im);rr(d,(0,0,44,44),9,fill=C[d_]);tx(d,22,20,'AB'[d_],36,NOIR,700);fin(im,f'badge{d_}.png')
molette()
def potard(n,c):
    o=[]
    for i in range(41):
        w=74;im=toile(w,w);d=ImageDraw.Draw(im);v=i/40;b=[5*S,5*S,69*S,69*S];d.arc(b,135,405,fill='#000000',width=6*S);a0,a1=sorted((270,135+270*v));d.arc(b,a0,max(a1,a0+1),fill=c,width=6*S);d.ellipse([15*S,15*S,59*S,59*S],fill='#3A3A42');a=(135+270*v)*math.pi/180;d.line([((37+r*math.cos(a))*S,(37+r*math.sin(a))*S) for r in(9,20)],fill='#FFFFFF',width=5*S);o.append(np.asarray(im.resize((w,w),Image.LANCZOS)))
    Image.fromarray(np.concatenate(o)).save(f'{OUT}/{n}.png')
for d_ in(0,1):potard(f'pot{d_}',C[d_])
def uni(n,c): # potentiomètre qui part de zéro
    o=[]
    for i in range(41):
        w=74;im=toile(w,w);d=ImageDraw.Draw(im);v=i/40;b=[5*S,5*S,69*S,69*S];d.arc(b,135,405,fill='#000000',width=6*S)
        if i:d.arc(b,135,135+270*v,fill=c,width=6*S)
        d.ellipse([15*S,15*S,59*S,59*S],fill='#3A3A42');a=(135+270*v)*math.pi/180;d.line([((37+r*math.cos(a))*S,(37+r*math.sin(a))*S) for r in(9,20)],fill='#FFFFFF',width=5*S);o.append(np.asarray(im.resize((w,w),Image.LANCZOS)))
    Image.fromarray(np.concatenate(o)).save(f'{OUT}/{n}.png')
uni('potm','#E9E8EE')
for n,c in(('vu0',C[0]),('vu1',C[1]),('vum','#E9E8EE')):
    o=[]
    for i in range(17):
        a=np.zeros((272,14,4),'uint8');a[...,3]=255
        for j in range(16):
            q=c if j<11 else JAUNE if j<14 else ROUGE;q=[int(q[k:k+2],16) for k in(1,3,5)];y=272-17*(j+1);a[y+1:y+16,1:13,:3]=q if j<i else [v//7 for v in q]
        o.append(a)
    Image.fromarray(np.concatenate(o)).save(f'{OUT}/{n}.png')
# ================================================================ 1. PLATINES
CX=(356,648);CW=276
def f1(d):
    rr(d,(24,54,1256,210),8,fill=CREUX)
    for i in range(17):
        x=32+76*i;rr(d,(x-(1 if i%4==0 else .5),54,x+(1 if i%4==0 else .5),210),0,fill='#8A8794' if i%4==0 else '#3C3B44')
    rr(d,(32,131.5,1248,132.5),0,fill='#55535F');rr(d,(356,268,924,282),7,fill='#000000');rr(d,(639,264,641,286),0,fill='#8A8794')
    for x in CX:rr(d,(x,447,x+CW,471),6,fill='#000000');rr(d,(x,508,x+CW,514),3,fill='#000000');rr(d,(x+CW/2-1,500,x+CW/2+1,522),0,fill='#8A8794')
    for i in range(140):d.rectangle([(356+568*i/140)*S,586*S,(356+568*(i+1)/140)*S,594*S],fill=melange(C[0],'#000000',min(1,i/62)) if i<70 else melange('#000000',C[1],max(0,(i-78)/61)))
im=toile(20,20);ImageDraw.Draw(im).ellipse([2*S,2*S,18*S,18*S],fill='#FFFFFF');fin(im,'boule.png')
for d_ in(0,1):
    btn(f'sync{d_}_',134,58,mot('SYNC',27,700),C[d_]);btn(f'casq{d_}_',134,58,mot('Casque',26),C[d_]);btn(f'boucle{d_}_',134,58,lambda d,x,y,c:0,C[d_])
btn('div_',64,58,mot('÷2',28));btn('mul_',64,58,mot('×2',28))
t1=[page('p1',[],f1)]
for d_ in(0,1):
    y=4 if d_==0 else 212
    t1+=[img(f'badge{d_}.png',(24,y+2,44,44)),lab(x_(d_,'TIT'),(82,y,560,48),32,W,'Bold'),lab(x_(d_,'ART'),(652,y,256,48),25,MU,'Regular'),lab(x_(d_,'TON'),(912,y,92,48),27,W,'SemiBold','right'),lab(x_(d_,'TPS'),(1008,y,96,48),29,W,'SemiBold','right'),lab(x_(d_,'BPM'),(1108,y-2,148,52),44,C[d_],'Bold','right')]
    t1+=[film(f'onde{d_}.png',4*HAUT,P(ON+d_*COL+i),(32+19*i,55 if d_==0 else 133,19,76)) for i in range(COL)]
for d_ in(0,1):t1.append(ent('tete','Slider',{"version":4,"sliderType":"TrackAndThumb","direction":"Horizontal","thumbImage":f'tetm{d_}.png',"thumbTrackVisible":False,"revealedImage":"","revealType":"Normal","handleName":p(d_,'TETE')},(30,54 if d_==0 else 133,1220,77)))
for d_ in(0,1):im=toile(4,77);rr(ImageDraw.Draw(im),(0,0,4,77),1,fill=ROUGE);fin(im,f'tetm{d_}.png')
t1.append(xy(g('LIB'),g('LIB'),(24,54,1232,156)) if 0 else img('vide.png',(24,54,1232,156)))
for d_ in(0,1):
    mx,my=(12,280) if d_==0 else (936,280);x=CX[d_]
    t1+=[img('molette.png',(mx,my,332,332)),film(f'trait{d_}.png',24,p(d_,'ANG'),(mx,my,332,332)),img(f'sigle{d_}.png',(mx+130,my+116,72,48)),lab(x_(d_,'BPM'),(mx+106,my+172,120,36),27,W,'SemiBold','horizontallyCentred'),
      img(f'cue{d_}0.png',(mx+120,my+16,92,52),[si(p(d_,'CUE'),0,2)]),img(f'cue{d_}1.png',(mx+120,my+16,92,52),[si(p(d_,'CUE'),1,2)]),img(f'play{d_}0.png',(mx+120,my+264,92,52),[si(p(d_,'PLY'),0,2)]),img(f'play{d_}1.png',(mx+120,my+264,92,52),[si(p(d_,'PLY'),1,2)]),xy(p(d_,'JX'),p(d_,'JY'),(mx,my,332,332))]
    k=K['kB2']*d_
    t1+=[img(f'sync{d_}_0.png',(x,298,134,58),[si(p(d_,'SYN'),0,2)]),img(f'sync{d_}_1.png',(x,298,134,58),[si(p(d_,'SYN'),1,2)]),cmd(K['kSync']+k,(x,298,134,58)),bou(f'casq{d_}_',p(d_,'CAS'),(x+142,298,134,58)),
      img(f'boucle{d_}_0.png',(x,366,134,58),[si(p(d_,'BOU'),0,2)]),img(f'boucle{d_}_1.png',(x,366,134,58),[si(p(d_,'BOU'),1,2)]),lab(x_(d_,'LON'),(x+4,366,126,56),26,W,'SemiBold','horizontallyCentred',[si(p(d_,'BOU'),0,2)]),lab(x_(d_,'LON'),(x+4,366,126,56),26,NOIR,'Bold','horizontallyCentred',[si(p(d_,'BOU'),1,2)]),cmd(K['kBoucle']+k,(x,366,134,58)),cmd(K['kDiv']+k,(x+142,366,64,58),'div_'),cmd(K['kMul']+k,(x+212,366,64,58),'mul_'),
      curseur(p(d_,'CHE'),(x,439,CW,40),'aig.png',rev=f'passe{d_}.png'),curseur(p(d_,'TEM'),(x,487,CW,48),'cap_h.png'),lab(x_(d_,'PCT'),(x+(0 if d_==0 else 150),530,126,30),23,MU,'SemiBold','left' if d_==0 else 'right')]
t1+=[curseur(g('PHA'),(356,265,568,20),'boule.png',foc='No'),curseur(g('CRO'),(356,560,568,60),'cap_x.png')]+bandeau
# ================================================================ 2. MORCEAUX
LX,LW,Y0,PASY=332,936,56,56
for n,w,c in(('sel',LW-44,'#3A3A46'),('sels',252,'#3A3A46')):im=toile(w,52);rr(ImageDraw.Draw(im),(0,0,w,52),9,fill=c);fin(im,n+'.png')
o=[]
for c in(None,'#7BE08D',C[0],C[1]):im=toile(10,44);c and rr(ImageDraw.Draw(im),(1,0,9,44),4,fill=c);o.append(np.asarray(im.resize((10,44),Image.LANCZOS)))
Image.fromarray(np.concatenate(o)).save(f'{OUT}/etat.png')
im=toile(36,90);rr(ImageDraw.Draw(im),(6,2,30,88),12,fill='#77757F');fin(im,'asc.png')
for i,t in enumerate(('Titre','Artiste','BPM','Tonalité')):btn(f'tri{i}_',126,54,mot(t,25))
btn('scan_',150,54,mot('Relire',25))
for d_ in(0,1):
    im=toile(200,66);d=ImageDraw.Draw(im);rr(d,(0,0,200,66),12,fill=C[d_]);tx(d,100,31,'Charger '+'AB'[d_],30,NOIR,700);fin(im,f'chg{d_}_0.png');im=toile(200,66);d=ImageDraw.Draw(im);rr(d,(0,0,200,66),12,fill=W);tx(d,100,31,'Charger '+'AB'[d_],30,NOIR,700);fin(im,f'chg{d_}_1.png')
def foyer(cible,b):return ent('defilement','foyerDEF',{"version":1,"handleName":"Data"},b,(),'Yes',rem=[('Data',g(cible))])
t2=[page('p2',[(12,8,320-8,540),(324,8,1272,540)],lambda d:[tx(d,x,34,t,22,MU,600,a) for x,t,a in((28,'DOSSIERS','lm'),(LX+30,'TITRE','lm'),(LX+400,'ARTISTE','lm'),(LX+686,'BPM','rm'),(LX+766,'TON','rm'),(LX+862,'DURÉE','rm'))]),foyer('DEF',(324,50,900,488))]
for i in range(8):
    y=Y0+PASY*i+4;s=si(g('SELI'),i,LIG+1)
    t2+=[img('sels.png',(20,y,252,52),[si(g('GSEL'),i,SRC+1)]),lab(P(TG+i),(32,y,236,52),26,W),cmd(K['kSource']+i,(16,y-2,260,56)),img('sel.png',(LX+4,y,LW-44,52),[s]),film('etat.png',4,P(ETA+i),(LX+12,y+4,10,44)),lab(P(TL+i),(LX+30,y,360,52),28,W),lab(P(TL+LIG+i),(LX+400,y,206,52),25,MU,'Regular'),lab(P(TL+2*LIG+i),(LX+596,y,92,52),27,W,'SemiBold','right'),lab(P(TL+3*LIG+i),(LX+694,y,74,52),26,W,'SemiBold','right'),lab(P(TL+4*LIG+i),(LX+776,y,88,52),25,MU,'Regular','right'),cmd(K['kLigne']+i,(LX,y-2,LW-44,56))]
t2+=[curseur(g('ASG'),(274,58,36,476),'asc.png','Vertical',foc='No'),curseur(g('ASC'),(1230,58,36,476),'asc.png','Vertical',foc='No'),cmd(K['kCharge'],(12,552,200,66),'chg0_'),cmd(K['kB2']+K['kCharge'],(220,552,200,66),'chg1_'),lab(P(TNB),(436,552,130,66),22,MU,'Regular')]
t2=t2[:-1]+[lab(P(TNB),(1024-6,558,250,54),22,MU,'Regular','right')]+[bou(f'tri{i}_',g('TRI'),(434+130*i,558,126,54),(),i,4) for i in range(4)]+[cmd(K['kScan'],(956-2,558,110,54),'rel_')]+bandeau
btn('rel_',110,54,mot('Relire',25))
# ================================================================ 3. MIXAGE
NOMS=(('GAI','Gain'),('EQH','Aigus'),('EQM','Médiums'),('EQL','Graves'),('FIL','Filtre'),('FXF','Effet'))
def f3(d):
    for d_ in(0,1):
        X=24 if d_==0 else 836
        for i,(n,t) in enumerate(NOMS):tx(d,X+70+140*(i%2)+(0 if d_==0 else 140),156+152*(i//2),t,24,MU)
        a=X+338 if d_==0 else X+48+20;rr(d,(a-2.5,46,a+2.5,478),2,fill='#000000')
    for y,t in((156,'Salle'),(308,'Casque'),(460,'Casque : mix')):tx(d,640,y,t,24,MU)
    for i in range(200):d.rectangle([(160+960*i/200)*S,570*S,(160+960*(i+1)/200)*S,580*S],fill=melange(C[0],'#000000',min(1,i/90)) if i<100 else melange('#000000',C[1],max(0,(i-110)/89)))
t3=[page('p3',[(12,8,448,520),(456,8,824,520),(832,8,1268,520),(12,528,1268,620)],f3)]
for d_ in(0,1):
    X=24 if d_==0 else 836;o=0 if d_==0 else 140
    for i,(n,t) in enumerate(NOMS):t3.append(pot(f'pot{d_}.png',41,p(d_,n),(X+o+70-55+140*(i%2),24+152*(i//2),110,110)))
    a=X+338 if d_==0 else X+68
    t3+=[curseur(p(d_,'VOLU'),(a-28,34,56,456),'cap_v.png','Vertical'),film(f'vu{d_}.png',17,p(d_,'VU'),(a+42 if d_==0 else a-56,34,16,456)),lab(x_(d_,'BPM'),(X+o+10,472,260,40),27,C[d_],'Bold','horizontallyCentred')]
t3+=[pot('potm.png',41,g('SAL'),(585,24,110,110)),pot('potm.png',41,g('CVO'),(585,176,110,110)),pot('potm.png',41,g('CMX'),(585,328,110,110)),film('vum.png',17,g('VUG'),(490,34,18,420)),film('vum.png',17,g('VUD'),(514,34,18,420)),bou('cc0_',p(0,'CAS'),(716,34,92,70)),bou('cc1_',p(1,'CAS'),(716,114,92,70)),curseur(g('CRO'),(140,540,1000,70),'cap_x.png')]+bandeau
for d_ in(0,1):btn(f'cc{d_}_',92,70,lambda d,x,y,c,d_=d_:(tx(d,x,y-14,'Casque',23,c),tx(d,x,y+13,'AB'[d_],30,c,700)),C[d_])
# ================================================================ 4. PADS
PX,PY,PW,PH=24,80,222,134
for d_ in(0,1):
    for on in(0,1):im=toile(PW-10,PH-10);rr(ImageDraw.Draw(im),(0,0,PW-10,PH-10),14,fill=C[d_] if on else melange(C[d_],BLOC,.78));fin(im,f'case{d_}{on}.png')
for i,t in enumerate(('Platines','Repères','Roulés','Effets')):btn(f'bq{i}_',214,58,mot('ABCD'[i]+'  '+t,27))
btn('eff_',310,64,mot('Effacer un repère',27),ROUGE)
t4=[page('p4',[(12,8,924,620),(932,8,1268,620)],lambda d:[tx(d,948,y,t,24,MU,600,'lm') for y,t in((40,'Effet : intensité'),)]+[tx(d,1020,176,'A',30,C[0],700),tx(d,1180,176,'B',30,C[1],700),tx(d,948,330,'La pression sur le pad',23,MU,400,'lm'),tx(d,948,358,'renforce l’effet.',23,MU,400,'lm'),tx(d,948,404,'À gauche la platine A,',23,MU,400,'lm'),tx(d,948,432,'à droite la platine B.',23,MU,400,'lm')])]
t4+=[bou(f'bq{i}_',g('BQ'),(PX+222*i,16,214,58),(),i,4) for i in range(4)]
for i in range(16):
    d_=(i&3)//2;x,y=PX+PW*(i%4),PY+PH*(3-i//4);t4+=[img(f'case{d_}0.png',(x,y,PW-10,PH-10),[si(P(LU+i),0,2)]),img(f'case{d_}1.png',(x,y,PW-10,PH-10),[si(P(LU+i),1,2)]),lab(P(TPN+i),(x+4,y,PW-18,PH-10),29,W,'SemiBold','horizontallyCentred',[si(P(LU+i),0,2)]),lab(P(TPN+i),(x+4,y,PW-18,PH-10),29,NOIR,'Bold','horizontallyCentred',[si(P(LU+i),1,2)])]
t4+=[xy(g('FXX'),g('FXY'),(PX,PY,PW*4,PH*4)),pot('pot0.png',41,p(0,'FXF'),(965,58,110,110)),pot('pot1.png',41,p(1,'FXF'),(1125,58,110,110)),bou('eff_',g('EFF'),(945,220,310,64))]+bandeau
# ================================================================ 5. RÉGLAGES
RG=(('Bague de la molette',('Scratch','Pousser'),'POU',2),('Plage du tempo',('±8 %','±16 %','±50 %'),'PLA',3),('Crossfader',('Doux','Franc'),'CRB',2),('Sortie',('Stéréo','Casque G, salle D'),'SOR',2),('Pads de la MPC',('Non','Oui'),'PAD',2),('Lumière des pads',('Non','Oui'),'LUM',2))
def f5(d):
    for i,(t,_,_,_) in enumerate(RG):tx(d,32,56+86*i,t,26,W,600,'lm')
    for d_ in(0,1):tx(d,700+290*d_,44,'Platine '+'AB'[d_],28,C[d_],700,'lm')
    tx(d,176,566,'Molette DJ 0.3',25,W,600,'lm');tx(d,176,594,'Free, open source. whiteritual.fr' if EN else 'Libre et gratuit. whiteritual.fr',22,MU,400,'lm')
t5=[page('p5',[(12,8,676,620),(684,8,1268,620)],f5),img('logo.png',(36,524,110,91))]
teinte('logo',110,W).save(f'{OUT}/logo.png')
for i,(t,v,h,k) in enumerate(RG):
    w=(400-8*(len(v)-1))/len(v)
    for j,m in enumerate(v):n=f'r{i}{j}_';btn(n,int(w),62,mot(m,22 if len(m)>9 else 25));t5.append(bou(n,g(h),(264+j*(w+8),24+86*i,int(w),62),(),j,k))
AC=(('Note fixe','NOT'),('Calé','CAL'),('Glisse','GLI'));OP=(('◀ Grille','kGMoins'),('Grille ▶','kGPlus'),('BPM ÷2','kDemi'),('BPM ×2','kDouble'),('Note −','kNMoins'),('Note +','kNPlus'),('1er temps ici','kIci'),('Tempo 0','kZero'))
def grl(s):
    def f(d,x,y,c):tx(d,x+(10 if s<0 else -10),y-1,'Grille',25,c);pol(d,x+44*s,y,[(-6*s,-9),(8*s,0),(-6*s,9)],c)
    return f
for d_ in(0,1):
    X=700+290*d_
    for i,(t,h) in enumerate(AC):btn(f'ac{d_}{i}_',274,54,mot(t,26),C[d_]);t5.append(bou(f'ac{d_}{i}_',p(d_,h),(X,72+62*i,274,54)))
    for i,(t,h) in enumerate(OP):
        if d_==0:btn(f'op{i}_',133,62,grl(-1 if i==0 else 1) if i<2 else mot(t,22 if len(t)>9 else 25))
        t5.append(cmd(K[h]+d_*K['kB2'],(X+141*(i%2),272+72*(i//2),133,62),f'op{i}_'))
    t5.append(lab(x_(d_,'TON'),(X+150,24,124,40),26,W,'SemiBold','right'))
t5+=bandeau
# ================================================================ 6. À PROPOS : l'appli, le groupe, le QR code, comme dans Molette
LIEN='https://www.whiteritual.fr/links/'
TXT=('Molette DJ, a gift from White Ritual',[('What is it?','Two click-wheel decks for your MPC: sync, loops, hot cues and effects, with no phone and no computer. Free, and open source.'),('Who is talking?','Ricardo, aka zNo. I founded White Ritual in Strasbourg, France, in 2019: darkwave and electro-rock, with Lily, Cedric and Nicolas. Two of our tracks are already inside: mix them.'),('Want to help?','Follow us: that matters most. And to buy us a coffee, grab a track on Bandcamp, it costs about the same.')],'Mix our two tracks','Blue Shadow and In & Out','Scan and follow us','About') if EN else ('Molette DJ, offerte par White Ritual',[('C’est quoi ?','Deux platines à molette pour ta MPC : synchro, boucles, repères et effets, sans téléphone ni ordinateur. Gratuit, et le code est ouvert.'),('Qui parle ?','Ricardo, alias zNo. J’ai fondé White Ritual à Strasbourg en 2019 : darkwave et électro-rock, avec Lily, Cédric et Nicolas. Deux de nos morceaux sont déjà dedans : mixe-les.'),('Tu veux nous aider ?','Abonne-toi : c’est ce qui compte le plus. Et pour nous payer un café, prends un titre sur Bandcamp, c’est à peu près le même prix.')],'Mixe nos morceaux','Blue Shadow et In & Out','Scanne et abonne-toi','À propos')
def couper(t,h,l,w):
    f=police(w,h);o=[];c=''
    for m in t.split(' '):
        if m in(':','?','!',';') and c:c+=' '+m;continue
        if c and f.getlength(c+' '+m)>l*S:o.append(c);c=m
        else:c=(c+' '+m).strip()
    return o+[c]
def f6(d):
    tx(d,70,42,TXT[5],29,W,600,'lm');tx(d,840,42,'White Ritual',29,W,600,'lm')
    for a,b in((20,796),(824,1260)):rr(d,(a,67,b,68),0,fill=TRAIT)
    y=100
    for l in couper(TXT[0],31,392,700):tx(d,392,y,l,31,W,700,'lm');y+=34
    y+=8
    for a,t in TXT[1]:
        tx(d,392,y,a,26,C[0],700,'lm');y+=31
        for l in couper(t,24,392,400):tx(d,392,y,l,24,'#DAD6E4',400,'lm');y+=28
        y+=12
    assert y<618,('texte trop long',y)
    rr(d,(868,84,1216,480),14,fill='#FFFFFF');tx(d,1042,424,TXT[4],27,'#120b14',700);tx(d,1042,456,'whiteritual.fr/links',23,'#4a4452',600)
def p6():
    import segno,io
    r=page('p6',[(12,8,804,620),(816,8,1268,620)],f6);b=Image.open(f'{OUT}/p6.png')
    q=Image.open(ICI+'/art/groupe.png').convert('RGB').crop((62,0,1087,1369));h=544;w=round(1025*h/1369);q=q.resize((w,h),Image.LANCZOS).crop(((w-352)//2,0,(w-352)//2+352,h));m=Image.new('L',(704,h*2),255);dm=ImageDraw.Draw(m);dm.rectangle((0,h*2-24,24,h*2),fill=0);dm.ellipse((0,h*2-48,48,h*2),fill=255);b.paste(q,(20,68),m.resize((352,h),Image.LANCZOS))
    q=segno.make(LIEN,error='m',micro=False);k=312//q.symbol_size(border=2)[0];o=io.BytesIO();q.save(o,kind='png',scale=k,border=2,dark='#000',light='#fff');o.seek(0);z=Image.open(o).convert('RGB');b.paste(z,(868+(348-z.width)//2,92+(312-z.height)//2));b.save(f'{OUT}/p6.png')
    z=Image.open(ICI+'/art/in_and_out.jpg').convert('RGB').resize((84,84),Image.LANCZOS)
    def f(d,x,y,c):iplay(d,372,51,c,1.05);tx(d,110,38,TXT[2],28,c,700,'lm');tx(d,110,68,TXT[3],22,c,400,'lm')
    btn('duo_',404,104,f,C[0])
    for on in(0,1):u=Image.open(f'{OUT}/duo_{on}.png');u.paste(z,(10,10));u.save(f'{OUT}/duo_{on}.png')
    return r
t6=[p6(),cmd(K['kDuo'],(840,496,404,104),'duo_')]+bandeau
# ================================================================ assemblage
BG={"version":1,"focussed":{"version":1,"colour":"0","image":""},"unfocussed":{"version":1,"colour":"0","image":""}}
def comp(c,col=0,act=()):
    bg=json.loads(json.dumps(BG))
    if col:bg['focussed']['colour']=bg['unfocussed']['colour']='ff101012'
    return{"version":2,"actions":list(act),"backgroundData":bg,"ignoreMousePresses":False,"disableCoarseDataWheel":False,"componentsData":c}
def tab(n,i,c):return{"version":1,"tabName":L(n),"fnKeyIndex":i,"fnKeySubIndex":0,"componentDefinition":comp(c,1),"qlinkBoundsData":[]}
foy=comp([ent('cran','Knob',{"version":3,"knobType":"FilmStrip","filmStrip":'vide2.png',"numFrames":2,"invert":False,"dragOrientation":"Vertical","handleName":'Data'},(0,0,1280,628)),ent('cadre de foyer','Focus',{"version":1,"backgroundColour":"00000000","outlineColour":"609b63ff","backgroundInset":2.0,"outlineThickness":1.0},(0,0,900,488),(),'No','WhenFocussed')],0,[{"version":1,"onAction":"Mouse Down","handler":"Q-Link","handleName":"Data","additionalData":""},{"version":1,"onAction":"Enter Pressed","handler":"Toggle Switch","handleName":g('ENT'),"additionalData":""}])
PAGES=[('PLATINES',t1),('MORCEAUX',t2),('MIXAGE',t3),('PADS',t4),('RÉGLAGES',t5),('À PROPOS',t6)]
TUI={"pageData":{"version":1,"componentDefinitions":{"version":2,"importFiles":[],"localComponentDefinitions":[{"key":"foyerDEF","value":foy}]},"replacementStrings":[{"key":g('DEF'),"value":[' ']*101}],"info":{"version":1,"type":"CompleteDescription"},"tabs":[tab(n,i,c) for i,(n,c) in enumerate(PAGES)]}}
js=json.dumps(TUI);man=[f for f in set(re.findall(r'"([\w]+\.png)"',js)) if not os.path.exists(f'{OUT}/{f}')];assert not man,man
for f in os.listdir(OUT):
    if f.endswith('.png') and f'"{f}"' not in js:os.remove(f'{OUT}/{f}')
json.dump(TUI,open(OUT+'/TUI.json','w'),ensure_ascii=False,indent=1)
q_=lambda d,n:D0+d*D['ND']+D[n]
def ql(c): # par colonnes de quatre, de haut en bas
    o=[13,9,5,1,14,10,6,2,15,11,7,3,16,12,8,4];m={i:-1 for i in range(1,17)}
    for a,b in zip(o,c):m[a]=b
    return{f'Q-Link {i}':m[i] for i in range(1,17)}
A_,B_=[[q_(d,n) for n in('EQH','EQM','EQL','FIL')] for d in(0,1)];VO=[q_(0,'VOLU'),q_(1,'VOLU'),G['CRO'],G['SAL']];TE=[q_(0,'TEM'),q_(1,'TEM'),q_(0,'FXF'),q_(1,'FXF')]
TB=[VO+A_+B_+TE,[G['DEF'],q_(0,'VOLU'),q_(1,'VOLU'),G['CRO']]+A_+B_+TE,VO+A_+B_+TE,[q_(0,'FXF'),q_(1,'FXF'),q_(0,'FIL'),q_(1,'FIL')]+A_+B_+VO,[q_(0,'GAI'),q_(1,'GAI'),G['CMX'],G['CVO']]+A_+B_+VO,VO+A_+B_+TE]
json.dump({"version":4,"info":{"version":1,"type":"CompleteDescription"},"Screen Mode Q-Links":{"version":4,"map":[{"Tab":i+1,"SubTab":1,"Bank Direction":"Column","Q-Links":ql(c)} for i,c in enumerate(TB)]},"Program Mode Q-Links":ql(TB[0])},open(OUT+'/Q-Links.json','w'),indent=1)
t=sum(Image.open(f'{OUT}/{f}').size[0]*Image.open(f'{OUT}/{f}').size[1]*4 for f in os.listdir(OUT) if f.endswith('.png'));print(len(os.listdir(OUT)),'fichiers,',round(t/1e6),'Mo décodés,',[len(c) for _,c in PAGES],'éléments, plus haute image',max(Image.open(f'{OUT}/{f}').size[1] for f in os.listdir(OUT) if f.endswith('.png')))
# ---- vignettes du navigateur de sons
B=ICI+'/browser_images';im=toile(270,110,'#17171A');d=ImageDraw.Draw(im)
for x,c in((176,C[0]),(236,C[1])):d.ellipse([(x-28)*S,27*S,(x+28)*S,83*S],fill='#ECEBF0');d.ellipse([(x-11)*S,44*S,(x+11)*S,66*S],fill=c)
tx(d,14,40,'MOLETTE',32,W,900,'lm');tx(d,14,72,'DJ',32,C[0],900,'lm');q=teinte('sigle',52*S,W);im.alpha_composite(q,(62*S,57*S));m=Image.new('L',im.size,0);ImageDraw.Draw(m).rounded_rectangle((0,0,270*S-1,110*S-1),8*S,fill=255);im.putalpha(m);im.resize((270,110),Image.LANCZOS).save(B+'/soundsmode.png')
im=toile(64,64);d=ImageDraw.Draw(im);[(d.ellipse([(x-15)*S,17*S,(x+15)*S,47*S],fill='#ECEBF0'),d.ellipse([(x-6)*S,26*S,(x+6)*S,38*S],fill=c)) for x,c in((16,C[0]),(48,C[1]))];im.resize((64,64),Image.LANCZOS).save(B+'/trackedit.png')
