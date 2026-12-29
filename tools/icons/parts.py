from kit import *
import os,time,random
def rod(m,ma,z0=0,x=0,scale=1.0,big_c=None,gold=False):
    s=scale
    extrude([(-0.13*s,0.40*s),(0.13*s,0.40*s),(0.17*s,-0.62*s),(-0.17*s,-0.62*s)],0.14*s,(x,0,z0),ma,0.025*s,(PI/2,0,0)); extrude([(-0.05*s,0.25*s),(0.05*s,0.25*s),(0.08*s,-0.50*s),(-0.08*s,-0.50*s)],0.17*s,(x,0,z0),m.cast,0.01*s,(PI/2,0,0))
    extrude(ring(0.40*s,64),0.20*s,(x,0,z0-0.90*s),ma,0.03*s,(PI/2,0,0),[ring(0.26*s,64)]); extrude(ring(0.27*s,64),0.18*s,(x,0,z0-0.90*s),m.copper,0.01*s,(PI/2,0,0),[ring(0.235*s,64)])
    for q in (-1,1): cyl(0.075*s,0.46*s,(x+q*0.37*s,0,z0-0.92*s),'z',ma,0.02*s,32); cyl(0.085*s,0.10*s,(x+q*0.37*s,0,z0-1.16*s),'z',m.gold if gold else m.dark,0.01*s,6)
def crown(m,ma,z=0.55,x=0,s=1.0):
    lathe([(a*s,b*s) for a,b in [(0,0.52),(0.10,0.50),(0.30,0.46),(0.42,0.50),(0.50,0.50),(0.52,0.48),(0.52,0.42),(0.47,0.42),(0.47,0.38),(0.52,0.38),(0.52,0.31),(0.47,0.31),(0.47,0.27),(0.52,0.27),(0.52,0.20),(0.47,0.20),(0.47,0.14),(0.52,0.14),(0.515,-0.28),(0.46,-0.30),(0.44,0.0),(0,0.05)]],(x,0,z),m=ma)
    for q in (0.40,0.29,0.17): tor(0.495*s,0.018*s,(x,0,z+q*s),'z',m.dark)
    cyl(0.17*s,1.10*s,(x,0,z-0.07*s),'x',m.steel,0.02*s); cyl(0.10*s,1.12*s,(x,0,z-0.07*s),'x',m.dark,0)
def internals(m,l):
    if l==0: crown(m,m.cast); rod(m,m.iron)
    elif l==1: rod(m,m.steel,0.4,-0.55,1.1,gold=True); rod(m,m.steel,0.4,0.55,1.1,gold=True); [extrude(ring(0.24,48),0.2,(x,0,0.95),m.steel,0.02,(PI/2,0,0),[ring(0.15,48)]) for x in(-0.55,0.55)]
    elif l==2: crown(m,m.alu); rod(m,m.steel,gold=True)
    else:
        cyl(0.16,3.3,(0,0,0),'x',m.steel,0.02)
        for i,(x,a) in enumerate(((-1.15,0),(-0.38,PI),(0.38,PI),(1.15,0))):
            s=1 if a==0 else -1
            for q in(-0.22,0.22): extrude([(-0.24,0.42*s),(0.24,0.42*s),(0.46,-0.50*s),(0.30,-0.72*s),(-0.30,-0.72*s),(-0.46,-0.50*s)],0.12,(x+q,0,0),m.steel,0.03,(PI/2,0,PI/2))
            cyl(0.17,0.36,(x,0,0.30*s),'x',m.gold,0.01)
            crown(m,m.alu,0.30*s+1.05,x,0.62); extrude([(-0.07,0.95+0.30*s),(0.07,0.95+0.30*s),(0.10,0.30*s),(-0.10,0.30*s)],0.09,(x,0,0),m.steel,0.02,(PI/2,0,PI/2))
def turbo(m,x0=0,s=1.0,hot=None,cold=None):
    hot=hot or m.iron; cold=cold or m.alu; P=lambda x,y,z:(x0+x*s,y*s,z*s)
    for side,ma,R in ((-1,cold,0.62),(1,hot,0.52)):
        pts=[];rad=[]
        for i in range(26):
            t=i/25; a=-0.4+t*2*PI*0.97; r=R*(0.80+0.26*t); pts.append(P(side*0.42,r*math.cos(a),r*math.sin(a))); rad.append(0.45+0.75*t)
        e=(side*0.42,R*1.06*math.cos(-0.4+2*PI*0.97),R*1.06*math.sin(-0.4+2*PI*0.97)); pts+=[P(e[0],e[1]+0.02,e[2]+0.35),P(e[0],e[1],e[2]+0.8)]; rad+=[1.2,1.2]
        tube(pts,0.235*s,ma,radii=rad); cyl(0.31*s,0.05*s,P(e[0],e[1],e[2]+0.82),'z',ma,0.01); cyl(0.225*s,0.06*s,P(e[0],e[1],e[2]+0.83),'z',m.black,0)
        cyl(R*0.86*s,0.34*s,P(side*0.42,0,0),'x',ma,0.05*s)
    cyl(0.30*s,0.62*s,P(0,0,0),'x',m.cast,0.03*s); box((0.30*s,0.26*s,0.62*s),P(0,0,-0.1),m.cast,0.04*s)
    lathe([(a*s,b*s) for a,b in [(0.34,0.0),(0.46,0.0),(0.47,0.30),(0.44,0.42),(0.40,0.42),(0.37,0.30),(0.34,0.0)]],P(-0.62,0,0),m=cold,rot=(0,-PI/2,0)); cyl(0.36*s,0.02*s,P(-0.72,0,0),'x',m.dark,0)
    for i in range(12): a=2*PI*i/12; box((0.20*s,0.26*s,0.018*s),P(-0.80,0.19*math.cos(a),0.19*math.sin(a)),m.steel,0.0,(a,0.35,0))
    lathe([(a*s,b*s) for a,b in [(0,0.16),(0.05,0.15),(0.09,0.08),(0.10,0.0),(0,0.0)]],P(-0.86,0,0),m=m.gold,rot=(0,-PI/2,0))
    for i in range(8): a=2*PI*i/8; cyl(0.035*s,0.05*s,P(-0.60,0.53*math.cos(a),0.53*math.sin(a)),'x',m.dark,0.004,6)
def twin(m,l):
    c=[m.dark,m.alu,m.blue][l]; h=[m.iron,m.iron,m.burnt][l]
    for y in(0,1.45):
        n0=len(bpy.data.objects); before=set(bpy.data.objects); turbo(m,0,1,h,c)
        for o in set(bpy.data.objects)-before:
            if o.type in('MESH','CURVE'): o.location.y+=y; o.location.x+=y*0.55
def single(m,l): turbo(m,0,1,[m.iron,m.iron,m.burnt][l],[m.dark,m.alu,m.gold][l])
def blower(m,l):
    ma=[m.cast,m.alu,m.dark][l]
    box((2.3,1.05,0.75),(0,0,0),ma,0.18)
    for i in range(9): box((0.05,1.10,0.80),(-0.95+i*0.235,0,0.02),ma,0.02)
    box((1.9,0.95,0.32),(0,0,-0.55),m.cast,0.05); box((2.2,1.3,0.10),(0,0,-0.74),m.steel,0.02)
    for y in(-0.25,0.25): cyl(0.30,0.16,(-1.22,y,0),'x',m.steel,0.03)
    cyl(0.46 if l<2 else 0.40,0.34,(-1.46,0,0.0),'x',m.red if l==2 else m.steel,0.03); [tor(0.46 if l<2 else 0.40,0.02,(-1.56+i*0.06,0,0),'x',m.dark) for i in range(5)]; cyl(0.12,0.38,(-1.48,0,0),'x',m.gold,0.02,6)
    if l==0:
        for x in(-0.45,0.45): cyl(0.34,0.55,(x,0,0.62),'z',m.gold,0.02); cyl(0.42,0.12,(x,0,0.92),'z',m.steel,0.03); cyl(0.30,0.02,(x,0,0.99),'z',m.black,0)
    else: box((1.5,0.8,0.28),(0.1,0,0.52),m.carbon if l==2 else m.cast,0.10); cyl(0.36,0.45,(1.30,0,0.35),'x',m.alu,0.03); cyl(0.29,0.02,(1.535,0,0.35),'x',m.black,0)
def cone_filter(m,ma,x=0,r=0.62,y=0,z=0,s=1):
    n=40; L=1.1*s
    for i in range(n):
        a=2*PI*i/n; r0=r*s; r1=0.42*r*s/0.62*0.95
        o=box((L*1.04,0.13*s,0.048*s),(x,y+math.cos(a)*(r0+r1)/2,z+math.sin(a)*(r0+r1)/2),ma,0.02); tl=math.atan((r0-r1)/L); o.rotation_mode='QUATERNION'; o.rotation_quaternion=(Matrix.Rotation(a,3,'X')@Matrix.Rotation(-tl,3,'Z').to_4x4().to_3x3()).to_quaternion()
    r1=0.44*s; cyl(0.40*s,L,(x,y,z),'x',m.dark,0,64,0.55*s,rot=(0,-PI/2,0))
    cyl(r*s*1.08,0.16*s,(x-L/2-0.05*s,y,z),'x',m.black,0.05); cyl(0.46*s,0.12*s,(x+L/2+0.03*s,y,z),'x',m.alu,0.03)
def intake(m,l):
    if l==0:
        box((1.5,1.2,0.42),(0,0,-0.22),m.black,0.10); box((1.5,1.2,0.34),(0,0,0.20),m.dark,0.12)
        for i in range(6): box((0.05,0.9,0.04),(-0.5+i*0.2,0,0.38),m.black,0.01)
        for x in(-0.6,0.6): box((0.10,0.10,0.22),(x,-0.62,0.0),m.steel,0.02)
        tube([(0.7,0,0.15),(1.1,0,0.15),(1.4,0.1,0.25),(1.7,0.4,0.3)],0.25,m.black); [tor(0.26,0.03,(0.85+i*0.10,0,0.15),'x',m.dark) for i in range(3)]
    elif l==1: cone_filter(m,m.red); cyl(0.33,0.7,(0.95,0,0),'x',m.alu,0.03); [tor(0.345,0.03,(0.72+i*0.45,0,0),'x',m.steel) for i in(0,1)]
    elif l==2:
        cone_filter(m,m.red); tube([(0.55,0,0),(1.1,0,0),(1.55,0,0.05),(1.75,0.1,0.45),(1.8,0.2,1.0)],0.33,m.carbon); tor(0.35,0.035,(0.72,0,0),'x',m.steel); tor(0.35,0.035,(1.8,0.2,0.98),'z',m.steel)
    else:
        box((2.7,0.6,0.22),(0,0,-0.55),m.alu,0.04)
        for i in range(4):
            x=-1.0+i*0.67; cyl(0.24,0.5,(x,0,-0.2),'z',m.cast,0.02); box((0.52,0.52,0.16),(x,0,0.05),m.dark,0.03)
            lathe([(0.24,0.0),(0.25,0.35),(0.30,0.52),(0.37,0.60),(0.40,0.57),(0.34,0.48),(0.28,0.33),(0.27,0.0),(0.24,0.0)],(x,0,0.12),m=m.gold); cyl(0.235,0.02,(x,0,0.25),'z',m.black,0)
        cyl(0.06,2.7,(0,-0.36,-0.05),'x',m.blue,0.01); [cyl(0.05,0.3,(-1.0+i*0.67,-0.33,-0.22),'z',m.steel,0.01) for i in range(4)]
def exhaust(m,l):
    if l==0:
        o=cyl(0.42,1.6,(0,0,0),'x',m.cast,0.10); o.scale=(1.35,1,1) if False else (1,1,1); cyl(0.12,0.9,(1.2,0,0.1),'x',m.iron,0.01); tube([(-0.8,0,0),(-1.2,0,0),(-1.5,0.05,-0.1),(-1.9,0.1,-0.1)],0.12,m.iron)
    elif l==1:
        cyl(0.48,1.5,(0,0,0),'x',m.steel,0.08); [tor(0.485,0.018,(x,0,0),'x',m.dark) for x in(-0.55,0.55)]; tube([(0.7,0,0),(1.2,0,0),(1.6,0.1,0.15),(2.1,0.2,0.15)],0.17,m.steel)
        for y in(-0.20,0.24): lathe([(0.19,0),(0.21,0.62),(0.24,0.64),(0.24,0.60),(0.22,0)],(-0.72,y,0),m=m.steel,rot=(0,-PI/2,0)); cyl(0.19,0.02,(-1.20,y,0),'x',m.black,0)
    else:
        ma=m.steel if l==2 else m.burnt
        for i in range(4):
            x=-0.96+i*0.64; tube([(x,0,0.75),(x,-0.45,0.72),(x*0.75,-0.75,0.35),(x*0.35,-0.70,-0.15),(x*0.16,-0.45,-0.55),(x*0.12,-0.35,-0.95)],0.155,ma)
        box((2.6,0.10,0.42),(0,0.05,0.75),m.steel,0.03); lathe([(0.33,0.35),(0.30,0.0),(0.19,-0.35),(0.19,-0.75),(0.17,-0.75),(0.17,-0.35),(0.28,0.0),(0.31,0.35),(0.33,0.35)],(0,-0.38,-1.15),m=ma); [tor(0.21,0.03,(0,-0.38,-1.5-0.35*0),'z',m.gold)]
        if l==3: tube([(0,-0.38,-1.85),(0,-0.38,-2.0),(0.2,-0.38,-2.2),(0.9,-0.38,-2.25),(1.5,-0.38,-2.25)],0.19,ma); cyl(0.165,0.02,(1.505,-0.38,-2.25),'x',m.black,0)
def cams(m,l):
    ma=[m.iron,m.steel,m.steel,m.dark][l]; lobe=[m.iron,m.steel,m.gold,m.burnt][l]; k=[0.0,0.03,0.07,0.12][l]
    for y,ph in((-0.42,0.0),(0.42,1.9)):
        cyl(0.115,3.2,(0,y,0),'x',ma,0.01)
        for i in range(8):
            x=-1.2+i*0.36; a0=ph+(i//2)*PI/2; pts=[]
            for j in range(48):
                a=2*PI*j/48; c=max(0,math.cos(a)); r=0.21+(0.13+k)*c**3; pts.append((r*math.cos(a+a0),r*math.sin(a+a0)))
            extrude(pts,0.15,(x,y,0),lobe,0.01,(PI/2,0,PI/2))
        extrude(gear(26,0.42,0.05),0.13,(1.62,y,0),[m.iron,m.steel,m.blue,m.red][l],0.008,(PI/2,0,PI/2),[ring(0.075,20,0,(0.2*math.cos(q*2*PI/5),0.2*math.sin(q*2*PI/5))) for q in range(5)]); cyl(0.09,0.2,(1.68,y,0),'x',m.dark,0.01,6)
def ecu(m,l):
    ma=[m.black,m.alu,m.dark,m.red][l]; box((1.9,1.4,0.30),(0,0,0),ma,0.05)
    for i in range(9): box((0.06,1.15,0.10),(-0.72+i*0.18,0,0.19),ma,0.015)
    for x in(-0.45,0.45): box((0.72,0.20,0.24),(x,-0.78,0),m.black,0.03); [cyl(0.022,0.06,(x-0.26+i*0.075,-0.89,q),'y',m.gold,0,12) for i in range(8) for q in(-0.05,0.05)]
    for x in(-1.0,1.0):
        for y in(-0.5,0.5): box((0.24,0.24,0.06),(x,y,-0.11),ma,0.02); cyl(0.05,0.06,(x+0.03*(1 if x>0 else -1),y,-0.07),'z',m.steel,0.01,6)
    if l>=1: box((0.95,0.62,0.05),(0.05,0.12,0.26),m.screen,0.02)
    if l>=1:
        for i in range([0,3,5,6][l]): box((0.09,0.02+0.09*(i+1)*0.8,0.02),(-0.24+i*0.12,-0.10+0.045*(i+1)*0.8,0.295),m.led,0.0)
    if l==3:
        for i in range(5): cyl(0.045,0.05,(-0.75,-0.42+i*0.21,0.27),'z',[m.green,m.green,m.yellow,m.yellow,m.led][i],0.01,16)
def weight(m,l):
    if l==0:   # a full road seat
        for sx in(0,):
            box((1.0,1.0,0.30),(0,-0.1,0),m.black,0.12); box((0.95,0.28,1.25),(0,0.42,0.72),m.black,0.13,(-0.18,0,0)); box((0.52,0.20,0.32),(0,0.64,1.55),m.black,0.09,(-0.18,0,0))
            for x in(-0.44,0.44): box((0.16,1.0,0.22),(x,-0.1,0.14),m.dark,0.07); box((0.15,0.22,1.05),(x,0.34,0.72),m.dark,0.07,(-0.18,0,0))
            for x in(-0.35,0.35): box((0.08,1.0,0.10),(x,-0.05,-0.24),m.steel,0.02)
    elif l==1:  # race seat with belts
        prof=[(-0.55,0.0),(-0.60,0.5),(-0.50,1.0),(-0.42,1.45),(-0.22,1.72),(0.22,1.72),(0.42,1.45),(0.50,1.0),(0.60,0.5),(0.55,0.0)]
        extrude(prof,0.10,(0,0.42,0),m.red,0.05,(PI/2-0.2,0,0),[ring(0.075,20,0,(-0.17,1.32)),ring(0.075,20,0,(0.17,1.32))]); box((1.05,0.95,0.12),(0,0.0,0.0),m.red,0.06)
        for x in(-0.54,0.54): extrude([(-0.5,0),(0.5,0),(0.55,0.75),(0.25,0.42),(-0.45,0.26)],0.07,(x,0,0.0),m.red,0.03,(PI/2,0,PI/2))
        for x in(-0.17,0.17): tube([(x,0.62,1.38),(x,0.40,1.25),(x*0.9,0.28,0.7),(x*0.3,0.02,0.22)],0.05,m.black)
        cyl(0.09,0.06,(0,-0.02,0.24),'z',m.steel,0.02); box((0.8,0.7,0.08),(0,0.02,0.09),m.black,0.04)
    elif l==2:  # carbon door skin and window
        d=[(-1.3,-0.75),(1.1,-0.75),(1.25,-0.2),(1.2,0.25),(-1.3,0.25)]; extrude(d,0.09,(0,0,0),m.carbon,0.04,(PI/2,0,0)); w=[(-1.28,0.30),(1.18,0.30),(0.35,1.05),(-1.0,1.05)]
        extrude(w,0.05,(0,0.02,0),m.dark,0.02,(PI/2,0,0),[[(-1.18,0.38),(0.98,0.38),(0.30,0.97),(-0.94,0.97)]]); extrude([(-1.18,0.38),(0.98,0.38),(0.30,0.97),(-0.94,0.97)],0.015,(0,0.02,0),mat('glass',(0.25,0.42,0.55),0.0,0.05,1.0),0.0,(PI/2,0,0)); box((0.34,0.05,0.09),(-0.9,-0.09,0.05),m.red,0.03); [cyl(0.05,0.03,(x,-0.075,z),'y',m.steel,0.01,12) for x in(-1.15,0.95) for z in(-0.62,0.12)]
    else:       # tube chassis
        P={'a':(-1.5,-0.55,0),'b':(1.5,-0.55,0),'c':(1.5,0.55,0),'d':(-1.5,0.55,0),'e':(-0.6,-0.5,1.0),'f':(0.5,-0.45,1.05),'g':(0.5,0.45,1.05),'h':(-0.6,0.5,1.0),'i':(1.5,-0.45,0.4),'j':(1.5,0.45,0.4),'k':(-1.5,-0.45,0.5),'l':(-1.5,0.45,0.5)}
        for a,b in 'ab bc cd da ef fg gh he ki il'.split()[:8]+['ei','hj','ek','hl','ij','kl','bi','cj','ak','dl'] if False else ['ab','bc','cd','da','ef','fg','gh','he','fi','gj','ij','kl','ek','hl','ak','dl','bi','cj','eg','ae']: tube([P[a],P[b]],0.058,m.gold)
        for a,b in(('e',(-0.55,-0.55,0)),('f',(0.55,-0.55,0)),('g',(0.55,0.55,0)),('h',(-0.55,0.55,0))): tube([P[a],b],0.058,m.gold)
        for a,b in(((-0.55,-0.55,0),P['f']),((0.55,0.55,0),P['h']),((-0.55,-0.55,0),(-0.55,0.55,0)),((0.55,-0.55,0),(0.55,0.55,0)),((0.55,-0.55,0),P['i']),((-0.55,-0.55,0),P['k'])): tube([a,b],0.045,m.gold)
def brakes(m,l):
    R=[0.86,0.94,1.0,1.06][l]; disc=[m.cast,m.steel,m.steel,m.dark][l]; cal=[m.cast,m.blue,m.red,m.gold][l]; holes=[]; r90=(PI/2,0,0)
    if l>=2:
        for k in range(3):
            for i in range(18): a=2*PI*(i+k*0.33)/18; r=(0.62+0.13*k)*R; holes.append(ring(0.030,14,0,(r*math.cos(a),r*math.sin(a))))
    extrude(ring(R,96),0.05,(0,-0.07,0),disc,0.008,r90,[ring(0.50,64),*holes]); 
    if l>0:
        extrude(ring(R,96),0.05,(0,0.07,0),disc,0.008,r90,[ring(0.50,64)])
        for i in range(36): a=2*PI*i/36; box((0.38,0.10,0.02),(0.74*R*math.cos(a),0,0.74*R*math.sin(a)),m.iron,0,(0,-a+0.3,0))
    if l==1:
        for i in range(8): a=2*PI*i/8; box((0.34,0.02,0.035),(0.74*R*math.cos(a),-0.105,0.74*R*math.sin(a)),m.dark,0,(0,-a+0.6,0))
    lathe([(0.16,0.0),(0.46,0.0),(0.50,-0.05),(0.52,-0.16),(0.36,-0.20),(0.34,-0.10),(0.16,-0.10),(0.16,0)],(0,-0.22,0),m=[m.iron,m.dark,m.dark,m.blue][l],rot=r90)
    for i in range(5): a=2*PI*i/5+0.3; cyl(0.045,0.14,(0.30*math.cos(a),-0.26,0.30*math.sin(a)),'y',m.steel,0.01,24)
    n=[11,14,17,20][l]; a0=180-n*2+2
    arc=[(r*math.cos(a),r*math.sin(a)) for r,rng in ((R+0.13,range(0,n)),(0.60,range(n-1,-1,-1))) for a in [math.radians(a0+i*4.0) for i in rng]]
    extrude(arc,0.46,(0,0,0),cal,0.05,r90); q=[1,2,3,4][l]
    for i in range(q): a=math.radians(a0+(i+0.5)*n*4.0/q-2); cyl(0.105 if q<4 else 0.095,0.05,((R*0.87)*math.cos(a),-0.29,(R*0.87)*math.sin(a)),'y',cal,0.02); cyl(0.055,0.06,((R*0.87)*math.cos(a),-0.31,(R*0.87)*math.sin(a)),'y',m.dark,0.01,6)
def clutch(m,l):
    fw=[m.iron,m.cast,m.steel,m.steel,m.blue,m.red][l]; face=[m.iron,m.copper,m.gold,m.carbon,m.copper,m.burnt][l]; r90=(PI/2,0,0); discs=[1,1,2,3,4,5][l]
    extrude(gear(90,1.12,0.05),0.12,(0,0.35,0),fw,0.008,r90); extrude(ring(1.02,90),0.10,(0,0.27,0),fw,0.01,r90,[ring(0.2,40)])
    for k in range(discs):
        y=0.08-0.24*k; R=0.90
        if l<2: extrude(ring(R,80),0.05,(0,y,0),face,0.01,r90,[ring(0.55,64)]); [box((0.012,0.03,0.33),(0.73*math.cos(a),y-0.035,0.73*math.sin(a)),m.dark,0,(0,PI/2-a,0)) for a in[2*PI*i/20 for i in range(20)]]
        else:
            for i in range(6): a=2*PI*i/6+0.2*k; seg=[(r*math.cos(b),r*math.sin(b)) for r,rg in((R,range(0,9)),(0.55,range(8,-1,-1))) for b in[a+j*0.09-0.36 for j in rg]]; extrude(seg,0.06,(0,y,0),face,0.015,r90)
        extrude(ring(0.56,64),0.03,(0,y,0),m.steel,0.008,r90,[ring(0.12,24)]+[ring(0.10,20,0,(0.36*math.cos(q),0.36*math.sin(q))) for q in[2*PI*i/6 for i in range(6)]])
        for i in range(6): a=2*PI*i/6; o=tube([(0.36*math.cos(a)-math.sin(a)*t+0.055*math.cos(s)*math.cos(a),y+0.055*math.sin(s),0.36*math.sin(a)+math.cos(a)*t+0.055*math.cos(s)*math.sin(a)) for t,s in[(-0.13+0.26*j/40,j/40*2*PI*5) for j in range(41)]],0.016,[m.steel,m.blue,m.red,m.yellow,m.steel,m.gold][l],res=2)
        extrude(gear(18,0.17,0.03),0.16,(0,y-0.03,0),m.steel,0.005,r90,[ring(0.10,24)])
def tyre(m,l,s=1.0,at=(0,0,0)):
    W,R,ri=[(0.62,1.0,0.66),(0.62,1.0,0.66),(0.72,1.0,0.70),(0.80,1.0,0.68),(0.98,1.04,0.62),(1.16,1.10,0.56),(1.44,1.16,0.50)][l]; h=W/2
    prof=[(ri,-h*0.80),(ri+0.05,-h*0.92),((ri+R)/2,-h*1.06),(R-0.09,-h*0.98),(R-0.02,-h*0.84),(R,-h*0.6),(R+0.008,0),(R,h*0.6),(R-0.02,h*0.84),(R-0.09,h*0.98),((ri+R)/2,h*1.06),(ri+0.05,h*0.92),(ri,h*0.80)]
    lathe(prof,(0,0,0),m=m.rubber,rot=(PI/2,0,0),steps=128)
    n=[44,40,34,22,0,0,0][l]
    for i in range(n):
        a=2*PI*i/n
        for y,t in((-h*0.55,0.5),(h*0.55,-0.5)): box((0.030,h*0.72,0.05),((R-0.008)*math.cos(a),y,(R-0.008)*math.sin(a)),m.white if False else mat('g',(0.004,0.004,0.004),0,0.9) if i==0 and y<0 else bpy.data.materials['g'],0,(t if l==1 else t*0.6,-a,0))
    if n:
        for y in([-h*0.18,h*0.18] if l<3 else [0]): tor(R+0.004,0.028,(0,y,0),'y',bpy.data.materials['g'])
    # Rim
    rm=[m.cast,m.alu,m.steel,m.dark,m.alu,m.gold,m.red][l]
    lathe([(ri+0.02,-h*0.86),(ri-0.02,-h*0.90),(ri-0.05,-h*0.80),(ri-0.10,-h*0.3),(ri-0.10,h*0.8),(ri,h*0.86)],(0,0,0),m=rm,rot=(-PI/2,0,0) if False else (PI/2,0,0)); k=[5,5,10,6,5,8,12][l]
    sgn=-1
    for i in range(k): a=2*PI*i/k; box((ri-0.14,0.09,0.15 if k<8 else 0.085),((ri+0.0)*0.52*math.cos(a),sgn*h*0.62,(ri)*0.52*math.sin(a)),rm,0.03,(0,-a,0))
    cyl(0.17,0.16,(0,sgn*h*0.64,0),'y',rm,0.03); cyl(0.09,0.18,(0,sgn*h*0.66,0),'y',m.dark,0.02); cyl(ri-0.08,0.02,(0,h*0.2,0),'y',m.dark,0)
    if l==1: # drops of water
        random.seed(4)
        for i in range(16): a=random.uniform(-0.2,1.6); r=1.12+random.random()*0.28; bpy.ops.mesh.primitive_uv_sphere_add(radius=random.uniform(0.03,0.07),location=(r*math.cos(a),random.uniform(-0.3,0.2),r*math.sin(a)-0.2)); fin(bpy.context.object,m.led if False else m.blue)
    if l>=4: # letters band
        tor((ri+R)/2+0.02,0.012,(0,-h*1.05,0),'y',m.yellow if l==4 else m.white); tor((ri+R)/2+0.12,0.012,(0,-h*1.02,0),'y',m.yellow if l==4 else m.white)
def core(m,w,h,ma,rows,tanks,hose=None,y=0,z=0):
    box((w,0.26,h),(0,y+0.02,z),m.dark,0.01)
    for i in range(rows): zz=z-h/2+(i+0.5)*h/rows; box((w,0.30,h/rows*0.28),(0,y,zz),ma,0.006)
    n=int(w/0.055)
    for i in range(n): box((0.010,0.27,h),(-w/2+(i+0.5)*w/n,y,z),m.cast,0)
    for s in(-1,1): box((0.20,0.40,h+0.10),(s*(w/2+0.08),y,z),tanks,0.07)
    for s in(-1,1): box((w+0.1,0.34,0.05),(0,y,z+s*(h/2+0.02)),ma,0.01)
def cooler(m,l):
    w,h=[(1.3,0.55),(1.8,0.70),(2.1,0.95),(2.0,1.05)][l]; core(m,w,h,m.alu,[7,9,12,12][l],[m.black,m.alu,m.alu,m.dark][l])
    for s in(-1,1): x=s*(w/2+0.10); zz=h/2 if l==2 else 0.1; tube([(x,0,zz-0.1),(x,0,zz+0.25),(x+s*0.05,0.0,zz+0.42),(x+s*0.35,0,zz+0.50),(x+s*0.55,0,zz+0.50)],0.17,[m.black,m.blue,m.red,m.blue][l]); tor(0.185,0.025,(x+s*0.42,0,zz+0.50),'x',m.steel)
    if l==3:
        random.seed(3); ice=mat('ice',(0.70,0.88,1.0),0.0,0.08,1.0)
        for i in range(16): box((0.24,0.24,0.24),(-0.85+random.random()*1.7,-0.32+random.random()*0.14,-0.50+random.random()*0.35),ice,0.05,(random.random()*3,random.random()*3,random.random()*3))
def oil(m,l):
    def one(y=0,z=0,rows=9,w=1.7):
        h=rows*0.085; core(m,w,h,m.gold if l==3 else (m.dark if l==0 else m.alu),rows,[m.cast,m.dark,m.dark,m.dark][l],y=y,z=z)
        for s in(-1,1): x=s*(w/2+0.08); cyl(0.10,0.14,(x,y,z+h/2+0.12),'z',m.blue,0.01,6); cyl(0.11,0.16,(x,y,z+h/2+0.26),'z',m.red,0.01,6); tube([(x,y,z+h/2+0.3),(x,y,z+h/2+0.55),(x-s*0.1,y+0.1,z+h/2+0.8),(x-s*0.4,y+0.3,z+h/2+0.95)],0.085,m.black)
    if l==0: one(0,0,5,1.1)
    elif l==1: one(0,0,8)
    elif l==2: one(0,0,13); cyl(0.22,0.34,(0,-0.1,0.95),'z',m.alu,0.03); cyl(0.13,0.5,(0,-0.1,0.95),'x',m.blue,0.02,6)
    else: one(0.55,0.25,9); one(-0.25,-0.35,9); cyl(0.34,1.15,(1.55,-0.2,0.05),'z',m.alu,0.06); cyl(0.17,0.12,(1.55,-0.2,0.70),'z',m.blue,0.02)
def fuel(m,l):
    if l==0: tube([(-1.4,0,0),(-0.7,0,0),(-0.3,0,0.3),(0.3,0,-0.3),(0.7,0,0),(1.4,0,0)],0.09,m.black); [cyl(0.13,0.18,(s*1.35,0,0),'x',m.steel,0.02,6) for s in(-1,1)]; cyl(0.28,0.75,(0,0,0),'x',m.alu,0.05) if False else None
    elif l in(1,2):
        box((1.9,0.55,0.35),(0,0,0),m.alu,0.04); [box((0.05,0.62,0.55),(-0.85+i*0.17,0,0.05),m.blue if l==2 else m.alu,0.008) for i in range(11)]
        for s in(-1,1): cyl(0.12,0.22,(s*1.05,0,0),'x',m.blue,0.01,6); cyl(0.13,0.20,(s*1.22,0,0),'x',m.red,0.01,6); tube([(s*1.3,0,0),(s*1.6,0,0),(s*1.8,0.1,0.2),(s*1.85,0.2,0.6)],0.10,m.black)
        if l==2: cyl(0.26,1.4,(0,-0.55,-0.45),'x',m.gold,0.04); [cyl(0.10,0.2,(s*0.8,-0.55,-0.45),'x',m.blue,0.02,6) for s in(-1,1)]
    else:
        ice=mat('ice',(0.70,0.88,1.0),0.0,0.08,1.0); lathe([(0.0,-0.6),(0.62,-0.6),(0.66,-0.55),(0.66,0.5),(0.62,0.5),(0.60,-0.5),(0,-0.5)],(-0.45,0,0),m=m.alu); random.seed(1)
        for i in range(22): a=random.random()*7; r=random.random()*0.45; box((0.24,0.24,0.24),(-0.45+r*math.cos(a),r*math.sin(a),0.42+random.random()*0.22),ice,0.05,(random.random()*3,random.random()*3,0))
        tube([(-0.45+0.70*math.cos(t),0.70*math.sin(t),-0.35+t*0.035) for t in[i*0.4 for i in range(48)]],0.045,m.copper,res=3)
        for i in range(3): x=0.65+i*0.36; y=-0.5; cyl(0.10,0.45,(x,y,0),'z',[m.red,m.red,m.red][i],0.02); cyl(0.055,0.35,(x,y,-0.35),'z',m.steel,0.01); cyl(0.07,0.18,(x,y,0.30),'z',m.steel,0.01); tor(0.075,0.025,(x,y,0.36),'z',m.green); box((0.16,0.24,0.14),(x,y-0.12,0.12),m.black,0.02)
def diff(m,l):
    lathe([(0,-0.72),(0.36,-0.72),(0.42,-0.66),(0.66,-0.42),(0.74,-0.05),(0.74,0.10),(0.66,0.42),(0.42,0.66),(0.36,0.72),(0,0.72)],(0,0,0),'x',[m.iron,m.cast,m.dark,m.steel][l]); g=[m.iron,m.steel,m.steel,m.gold][l]
    extrude(gear(44,1.12,0.09),0.16,(0.10,0,0),g,0.012,(PI/2,0,PI/2),[ring(0.66,50)])
    for i in range(10): a=2*PI*i/10; cyl(0.05,0.10,(0.22,0.86*math.cos(a),0.86*math.sin(a)),'x',m.dark,0.01,6)
    for s in(-1,1): cyl(0.20,0.95,(s*1.1,0,0),'x',m.steel,0.02); extrude(ring(0.36,40),0.10,(s*1.6,0,0),m.steel,0.02,(PI/2,0,PI/2)); [cyl(0.045,0.08,(s*1.68,0.25*math.cos(a),0.25*math.sin(a)),'x',m.dark,0.01,6) for a in[2*PI*i/6 for i in range(6)]]
    cyl(0.42,0.55,(0.12+0.02,-1.35,0),'y',g,0.03,24,0.26); cyl(0.15,0.8,(0.12,-1.9,0),'y',m.steel,0.02)
    if l in(1,2):
        for i in range(5 if l==1 else 8): cyl(0.60,0.035,(-0.55-i*0.075,0,0),'x',m.copper if i%2 else m.steel,0.005)
    if l==3: box((0.5,0.30,0.30),(-0.6,-0.62,0),m.red,0.04)
def coil(m,l):
    sp=[m.black,m.red,m.yellow][l]; body=[m.dark,m.gold,m.blue][l]
    cyl(0.13,1.0,(0,0,0.75),'z',m.steel,0.01); cyl(0.24,1.1,(0,0,-0.55),'z',body,0.03)
    for z in(-0.32,-0.22) if l else (-0.22,): cyl(0.40,0.075,(0,0,z),'z',[m.dark,m.blue,m.red][l],0.015,20 if l else 48)
    if l: [tor(0.247,0.014,(0,0,-0.95+i*0.075),'z',m.dark) for i in range(9)]
    n=150; t0=[5.2,6.2,7.4][l]; tube([(0.36*math.cos(t*2*PI*t0),0.36*math.sin(t*2*PI*t0),-0.16+1.24*t) for t in[i/n for i in range(n+1)]],[0.075,0.068,0.058][l],sp,res=4)
    cyl(0.43,0.09,(0,0,1.14),'z',m.alu if l else m.dark,0.02); cyl(0.33,0.14,(0,0,1.25),'z',m.black,0.03); cyl(0.07,0.30,(0,0,1.38),'z',m.steel,0.01)
    for i in range(3): a=2*PI*i/3+0.5; cyl(0.045,0.22,(0.30*math.cos(a),0.30*math.sin(a),1.32),'z',m.steel,0.01,20)
    lathe([(0.10,-0.15),(0.21,-0.15),(0.21,0.15),(0.10,0.15),(0.10,-0.15)],(0,0,-1.22),'y',m.alu); cyl(0.10,0.36,(0,0,-1.22),'y',m.dark,0.01)
    if l==2: cyl(0.17,0.8,(0.55,0,-0.5),'z',m.blue,0.05); tube([(0.1,0,-0.95),(0.3,0,-1.05),(0.5,0,-1.05),(0.55,0,-0.9)],0.05,m.steel); cyl(0.10,0.1,(0.55,0,-0.05),'z',m.gold,0.02,12)
def wheelie(m,l):
    if l==0: ma=mat('off',(0.10,0.11,0.13),0.3,0.6); m.steel=m.gold=m.red=m.alu=ma; m.rubber=ma
    for y in(-0.45,0.45):
        tube([(-1.5,y,0.45),(1.2,y*0.75,-0.45)],0.06,m.gold); tube([(-1.5,y,-0.15),(1.2,y*0.75,-0.45)],0.06,m.gold); tube([(-0.6,y*0.9,0.15),(-0.5,y*0.9,-0.27)],0.045,m.steel)
        tyre_small(m,(1.25,y*0.75,-0.52))
    tube([(-0.6,-0.41,0.15),(-0.6,0.41,0.15)],0.05,m.steel); tube([(0.4,-0.38,-0.2),(0.4,0.38,-0.2)],0.05,m.steel); cyl(0.05,0.9,(1.25,0,-0.52),'y',m.steel,0.01); cyl(0.11,1.1,(-0.95,0,0.12),'x',m.red,0.02,rot=(0,PI/2+0.4,0)); [box((0.14,0.2,0.75),(-1.55,y,0.15),m.steel,0.03) for y in(-0.45,0.45)]
def tyre_small(m,c):
    lathe([(0.12,-0.11),(0.30,-0.12),(0.34,-0.07),(0.34,0.07),(0.30,0.12),(0.12,0.11)],c,'y',m.rubber); cyl(0.17,0.26,c,'y',m.alu,0.03)
def bottle(m,x=0,col=None,y=0,s=1.0,gauge=True):
    col=col or m.blue
    lathe([(0,-1.05),(0.30,-1.05),(0.40,-0.98),(0.42,-0.88),(0.42,0.62),(0.38,0.80),(0.25,0.95),(0.14,1.02),(0.14,1.12),(0,1.12)],(x,y,0),m=col); cyl(0.11,0.24,(x,y,1.20),'z',m.gold,0.02); cyl(0.07,0.34,(x+0.12,y,1.24),'x',m.gold,0.01); cyl(0.17,0.07,(x,y,1.40),'z',m.black,0.02,12)
    lathe([(0.424,-0.42),(0.428,-0.42),(0.428,0.28),(0.424,0.28)],(x,y,0),m=m.white); lathe([(0.431,-0.20),(0.433,-0.20),(0.433,0.06),(0.431,0.06)],(x,y,0),m=m.red)
    for z in(-0.72,0.52): lathe([(0.425,z-0.05),(0.45,z-0.05),(0.45,z+0.05),(0.425,z+0.05)],(x,y,0),m=m.steel)
    if gauge: cyl(0.16,0.08,(x-0.05,y-0.26,1.18),'y',m.steel,0.015); cyl(0.13,0.02,(x-0.05,y-0.31,1.18),'y',m.white,0)
def nitro(m,l):
    if l==0: g=mat('off',(0.16,0.17,0.19),0.3,0.5); m.gold=m.white=m.red=m.steel=g; bottle(m,0,g,gauge=False)
    elif l==1: bottle(m); cyl(0.17,0.4,(0.85,-0.2,-0.75),'z',m.blue,0.03); cyl(0.09,0.2,(0.85,-0.2,-0.47),'z',m.gold,0.01,6)
    elif l==2: bottle(m); [ (cyl(0.17,0.4,(0.80+i*0.42,-0.2,-0.75),'z',[m.blue,m.red][i],0.03),cyl(0.09,0.2,(0.80+i*0.42,-0.2,-0.47),'z',m.gold,0.01,6)) for i in(0,1)]
    elif l==3:
        bottle(m); cyl(0.09,1.7,(1.3,-0.2,0.2),'x',m.alu,0.02)
        for i in range(4): x=0.65+i*0.43; tube([(x,-0.2,0.2),(x,-0.45,0.1),(x,-0.5,-0.3),(x,-0.3,-0.65)],0.04,m.steel if i%2 else m.copper); cyl(0.09,0.3,(x,-0.3,-0.75),'z',m.blue if i%2==0 else m.red,0.02,6)
    else: bottle(m,-0.5); bottle(m,0.5); tube([(-0.35,0,1.24),(-0.1,-0.1,1.45),(0.2,-0.1,1.45),(0.35,0,1.24)],0.045,m.steel)
def bottles(m,n):
    for i in range(n): bottle(m,(i-(n-1)/2)*0.95,None,0)
def gearbox(m,n,kind):
    # The shafts with one pair of gears per speed
    hub={'STOCK':m.iron,'H':m.steel,'DOG':m.gold,'SEQ':m.red,'DCT':m.blue,'AUTO':m.dark}[kind]; L=0.42*n+0.5; r90=(PI/2,0,PI/2); w=min(0.26,2.6/n*0.62); st=min(0.42,3.0/n); L=st*n+0.6
    cyl(0.13,L+0.9,(0.1,0,0.55),'x',m.steel,0.02); cyl(0.13,L+0.5,(0,0,-0.55),'x',m.steel,0.02)
    for i in range(n):
        x=-st*(n-1)/2+i*st; k=0.36+0.38*(i/(max(1,n-1))); R1=k; R2=1.10-k
        extrude(gear(max(12,int(R1*34)),R1,0.06),w,(x,0,0.55),m.steel,0.008,r90); extrude(gear(max(12,int(R2*34)),R2,0.06),w,(x,0,-0.55),m.steel,0.008,r90)
        if i%2==0 and i<n-1: cyl(0.27,st-w+0.0,(x+st/2,0,0.55 if R1<0.6 else 0.55),'x',hub,0.01); cyl(0.30,max(0.03,st-w-0.02),(x+st/2,0,-0.55),'x',hub,0.01)
    if kind=='AUTO': lathe([(0,-0.28),(0.5,-0.28),(0.78,-0.12),(0.80,0.05),(0.6,0.26),(0.25,0.32),(0,0.32)],(-L/2-0.25,0,0.35),'x',m.cast)
    elif kind=='DCT': [cyl(0.62-0.14*i,0.12,(-L/2-0.15-0.13*i,0,0.4),'x',m.copper if i else m.steel,0.01) for i in(0,1)]
    else: extrude(gear(14,0.24,0.05),0.5,(-L/2-0.35,0,0.55),m.steel,0.005,r90)
def drive(m,kind):
    on=m.gold; off=mat('off',(0.13,0.14,0.16),0.5,0.5)
    for x,act in((-1.5,kind!='FWD'),(1.5,kind!='RWD')):
        c=on if act else off; cyl(0.075,2.1,(x,0,0),'y',c,0.01); 
        for y in(-1.15,1.15): lathe([(0.26,-0.16),(0.46,-0.18),(0.52,-0.12),(0.52,0.12),(0.46,0.18),(0.26,0.16)],(x,y,0),'y',m.rubber); cyl(0.28,0.30,(x,y,0),'y',c if act else m.cast,0.03)
        if act: lathe([(0,-0.3),(0.16,-0.3),(0.32,0),(0.16,0.3),(0,0.3)],(x,0,0),'y',m.steel)
    box((0.62,0.62,0.5),(1.05 if kind=='FWD' else 0.95,0,0.12),m.red,0.08); box((0.5,0.34,0.32),(0.42,0,0.05),m.cast,0.06)
    for x in(-0.2,0.05,0.3): cyl(0.07,0.5,(1.02+x-0.02,0,0.42),'y',m.steel,0.01)
    if kind!='FWD': cyl(0.08,1.75,(-0.65,0,0.0),'x',on,0.01)
    for y in(-0.55,0.55): box((3.4,0.07,0.07),(0,y,-0.12),m.dark,0.01)
def engine(m,kind,n):
    cov={'I':m.red,'V':m.blue,'W':m.gold,'B':m.cast,'R':m.yellow}[kind]
    if kind=='I':
        L=0.46*n+0.2; box((L,0.85,0.95),(0,0,-0.35),m.cast,0.05); box((L,0.80,0.42),(0,0,0.34),m.alu,0.04); box((L-0.05,0.70,0.26),(0,0,0.66),cov,0.10); box((L-0.3,0.7,0.30),(0,0,-0.95),m.dark,0.08)
        for i in range(n): x=-L/2+0.33+i*0.46; cyl(0.085,0.12,(x,0,0.80),'z',m.black,0.02,20); tube([(x,-0.42,0.30),(x,-0.75,0.28),(x*0.8,-0.92,0.0),(x*0.5,-0.85,-0.45)],0.10,m.burnt)
        for i in range(n): x=-L/2+0.33+i*0.46; cyl(0.05,0.06,(x,-0.43,-0.35),'y',m.steel,0.01,6)
        end=-L/2
    elif kind in 'VW':
        k=n//2; L=0.50*k+0.25; a=math.radians(38); box((L,0.62,0.85),(0,0,-0.45),m.cast,0.06); box((L-0.3,0.7,0.28),(0,0,-0.98),m.dark,0.08)
        for s in(-1,1):
            R=lambda y,z:(s*(y*math.cos(a)+z*math.sin(a)),-y*math.sin(a)+z*math.cos(a)); rot=(-s*a,0,0)
            for (y,z,d,ma,b) in((0.05,0.35,(L,0.62,0.85),m.cast,0.04),(0.05,0.90,(L,0.62,0.28),m.alu,0.03),(0.05,1.12,(L-0.06,0.50,0.20),cov,0.08)): q=R(y,z); box(d,(0,q[0],q[1]),ma,b,rot)
            for i in range(k):
                x=-L/2+0.375+i*0.5; q=R(0.05,1.25); cyl(0.06,0.10,(x,q[0],q[1]),'z',m.black,0.02,16,rot=rot); p=R(0.38,0.88); p2=R(0.70,0.70); p3=R(0.75,0.2); tube([(x,p[0],p[1]),(x,p2[0],p2[1]),(x*0.9,p3[0],p3[1]),(x*0.7,p3[0]*0.95,p3[1]-0.35)],0.085,m.burnt)
        box((L-0.25,0.50,0.34),(0,0,0.62),m.alu if kind=='V' else m.carbon,0.08); [tube([(-L/2+0.375+i*0.5,-0.42,0.55),(-L/2+0.375+i*0.5,-0.2,0.85),(-L/2+0.375+i*0.5,0.2,0.85),(-L/2+0.375+i*0.5,0.42,0.55)],0.09,m.alu) for i in range(k)]
        end=-L/2
    elif kind=='B':
        k=n//2; L=0.56*k+0.2; box((L,0.7,0.75),(0,0,0),m.cast,0.06)
        for s in(-1,1): box((L,0.75,0.62),(0,s*0.68,0),m.alu,0.04); box((L-0.05,0.24,0.66),(0,s*1.14,0),m.red,0.08); [tube([(-L/2+0.38+i*0.56,s*0.7,0.25),(-L/2+0.38+i*0.56,s*0.6,0.6),(-L/2+0.38+i*0.56,s*0.3,0.75),(-L/2+0.38+i*0.56,0,0.75)],0.11,m.alu) for i in range(k)]
        box((L-0.2,0.42,0.30),(0,0,0.80),m.dark,0.08); end=-L/2
    else:
        def epi(R,e,c=(0,0),n=90): return [(R*math.cos(t)+e*math.cos(3*t)+c[0],R*math.sin(t)+e*math.sin(3*t)+c[1]) for t in[2*PI*i/n for i in range(n)]]
        for i in range(n):
            y=i*0.62; extrude(epi(1.12,0.12),0.34,(0,y,0),m.alu,0.03,(PI/2,PI/2,0),[epi(0.92,0.13)]); extrude(epi(1.12,0.12),0.10,(0,y+0.28,0),m.cast,0.02,(PI/2,PI/2,0))
            tri=[(0.90*math.cos(q+PI/2)*1.0,0.90*math.sin(q+PI/2)) for q in(0,2*PI/3,4*PI/3)]; pts=[]
            for j in range(3):
                p,q=tri[j],tri[(j+1)%3]
                for t in range(12): t/=12; b=0.14*4*t*(1-t); mx=p[0]+(q[0]-p[0])*t; my=p[1]+(q[1]-p[1])*t; d=math.hypot(mx,my) or 1; pts.append((mx*(1+b/d),my*(1+b/d)))
            extrude(pts,0.30,(0.10,y,0),m.gold if i==0 else m.steel,0.02,(PI/2,0.35+i*PI,0),[ring(0.36,40)]); cyl(0.30,0.36,(0.08,y,0),'y',m.steel,0.02)
        return
    cyl(0.34,0.10,(end-0.10,0,-0.55 if kind!='B' else 0),'x',m.steel,0.02); cyl(0.20,0.10,(end-0.10,0.22 if kind!='B' else 0.3,0.05 if kind!='B' else 0.35),'x',m.dark,0.02); cyl(0.16,0.10,(end-0.10,-0.28,0.02 if kind!='B' else 0.3),'x',m.gold,0.02)
# ---- Menu --------------------------------------------------------------------------------------------------------------
def wrench(m,l=0):
    def one(ma,rot):
        pts=[(-0.16,-1.0),(0.16,-1.0),(0.16,0.72)]+[(0.46*math.cos(a),1.10+0.46*math.sin(a)) for a in[math.radians(-52+i*10) for i in range(12)]]+[(0.17,1.40),(0.17,1.05),(-0.17,1.05),(-0.17,1.40)]+[(0.46*math.cos(a),1.10+0.46*math.sin(a)) for a in[math.radians(122+i*10) for i in range(12)]]+[(-0.16,0.72)]
        o=extrude(pts,0.13,(0,0,0),ma,0.03,(PI/2,rot,0)); 
        b=extrude(ring(0.40,40),0.15,(0,0,0),ma,0.03,(PI/2,rot,0),[ring(0.22,6)]); c=Matrix.Rotation(rot,3,'Y')@Vector((0,0,-1.25)); b.location=c
    one(m.steel,0.75); 
    # Screwdriver across
    r=-0.75; d=lambda z:tuple(Matrix.Rotation(r,3,'Y')@Vector((0,-0.28,z))); cyl(0.075,1.5,d(0.55),'z',m.steel,0.01,rot=(0,r,0)); cyl(0.20,0.95,d(-0.70),'z',m.yellow,0.07,8,rot=(0,r,0)); cyl(0.14,0.16,d(-0.17),'z',m.black,0.03,rot=(0,r,0)); box((0.17,0.05,0.22),d(1.34),m.steel,0.01,(0,r,0))
def spray(m,l=0):
    cyl(0.42,1.35,(0,0,-0.2),'z',m.red,0.05); lathe([(0.42,0),(0.40,0.10),(0.28,0.22),(0.18,0.24),(0.18,0.32),(0,0.32)],(0,0,0.47),m=m.steel); cyl(0.13,0.22,(0,0,0.92),'z',m.white,0.03); cyl(0.045,0.05,(-0.13,0,0.95),'x',m.black,0.005); tor(0.42,0.03,(0,0,-0.86),'z',m.steel); tor(0.42,0.03,(0,0,0.47),'z',m.steel)
    lathe([(0.424,-0.35),(0.43,-0.35),(0.43,0.35),(0.424,0.35)],(0,0,-0.2),m=m.white)
    for i,c in enumerate((m.blue,m.yellow,m.green,m.red)): random.seed(i+3); [ (bpy.ops.mesh.primitive_uv_sphere_add(radius=random.uniform(0.05,0.13),location=(-0.45-random.random()*0.9,random.uniform(-0.2,0.2),0.95+random.uniform(-0.38,0.38))),fin(bpy.context.object,c)) for k in range(6)]
def gauge(m,l=0):
    r90=(PI/2,0,0); lathe([(0,0.25),(0.9,0.25),(1.0,0.1),(1.02,-0.2),(0.95,-0.24),(0.90,-0.18),(0,-0.12)],(0,0,0),m=m.steel,rot=r90) if False else None
    extrude(ring(1.02,80),0.42,(0,0.1,0),m.steel,0.05,r90,[ring(0.90,80)]); cyl(0.95,0.2,(0,0.18,0),'y',m.black,0.0); 
    for i in range(11): a=math.radians(225-i*27); big=i%2==0; box((0.20 if big else 0.12,0.03,0.05),(0.76*math.cos(a),0.06,0.76*math.sin(a)),m.white if i<8 else m.red,0.005,(0,-a,0))
    a=math.radians(20); extrude([(-0.16,-0.05),(0.72,-0.012),(0.72,0.012),(-0.16,0.05)],0.03,(0,0.0,0),m.red,0.01,(PI/2,-a,0)); cyl(0.10,0.12,(0,-0.01,0),'y',m.steel,0.02); box((0.42,0.03,0.20),(0,0.06,-0.45),m.led,0.01)
def folder(m,l=0):
    extrude([(-1.0,-0.7),(1.0,-0.7),(1.0,0.55),(-0.15,0.55),(-0.30,0.75),(-0.92,0.75),(-1.0,0.65)],0.10,(0,0.16,0),m.yellow,0.03,(PI/2,0,0)); [box((1.7,0.03,1.15),(0.0,0.06-i*0.05,0.06),m.white,0.005,(0.05,0,0)) for i in(0,1)]; extrude([(-1.0,-0.7),(1.0,-0.7),(1.12,0.38),(-0.88,0.38)],0.08,(0,-0.22,0),m.yellow,0.03,(PI/2+0.22,0,0)); 
    extrude(gear(10,0.30,0.08),0.07,(0.62,-0.42,-0.30),m.steel,0.02,(PI/2+0.22,0,0),[ring(0.12,24)])
def bulb(m,l=0):
    gl=mat('gl',(1.0,0.72,0.18),0.0,0.10,1.0,(1.0,0.55,0.08)); gl.node_tree.nodes['Principled BSDF'].inputs['Emission Strength'].default_value=0.7
    lathe([(0,0.95),(0.30,0.90),(0.55,0.72),(0.68,0.42),(0.66,0.12),(0.50,-0.18),(0.33,-0.42),(0.28,-0.62),(0,-0.62)],(0,0,0.2),m=gl); 
    for i in range(4): tor(0.27,0.055,(0,0,-0.50-i*0.11),'z',m.steel)
    cyl(0.25,0.45,(0,0,-0.66),'z',m.steel,0.03); cyl(0.14,0.12,(0,0,-0.95),'z',m.dark,0.04)
def tag(m,l=0):
    extrude([(-0.95,-0.45),(0.55,-0.45),(1.05,0.0),(0.55,0.45),(-0.95,0.45)],0.12,(0,0,0),m.green,0.04,(PI/2,0.5,0),[ring(0.12,30,0,(0.62,0.0))]); extrude(ring(0.18,36),0.15,tuple(Matrix.Rotation(0.5,3,'Y')@Vector((0.62,0,0))),m.steel,0.01,(PI/2,0.5,0),[ring(0.12,30)])
    R=Matrix.Rotation(0.5,3,'Y'); S=[(0.22*math.cos(a)*0.9,0.20+0.18*math.sin(a)) for a in[math.radians(20+i*25) for i in range(10)]]+[(0.20*math.cos(a),-0.18+0.18*math.sin(a)) for a in[math.radians(90-i*25) for i in range(11)]]; tube([tuple(R@Vector((x-0.25,-0.09,z*0.8))) for x,z in S],0.045,m.white); tube([tuple(R@Vector((-0.25,-0.09,z))) for z in(-0.38,0.40)],0.035,m.white); tube([tuple(R@Vector(p)) for p in((0.62,0,0),(0.95,-0.1,0.25),(1.25,0,0.35),(1.45,0.05,0.1))],0.03,m.white)
def flag(m,l=0):
    cyl(0.05,2.6,(-1.05,0,0),'z',m.steel,0.01); cyl(0.09,0.12,(-1.05,0,1.34),'z',m.gold,0.04)
    for i in range(8):
        for j in range(5): 
            f=lambda u:0.13*math.sin(u*0.95)*min(1,u/2.0); x0,x1=-1.0+i*0.265,-1.0+(i+1)*0.265; a=math.atan2(f(i+1)-f(i),0.265); box((math.hypot(0.265,f(i+1)-f(i))+0.006,0.035,0.268),((x0+x1)/2,(f(i)+f(i+1))/2,1.08-j*0.265-0.03*i*0.4),m.white if(i+j)%2 else m.black,0.0,(0,0,a))
def dice(m,l=0):
    def die(c,rot,ma,s):
        R=Matrix.Rotation(rot[2],3,'Z')@Matrix.Rotation(rot[1],3,'Y')@Matrix.Rotation(rot[0],3,'X'); box((s,s,s),c,ma,0.14*s,rot); h=s/2+0.002; d=0.26*s
        F={(0,-1,0):[(0,0)],(0,0,1):[(-d,-d),(d,d),(-d,d),(d,-d),(0,0)],(1,0,0):[(-d,-d),(0,0),(d,d)],(-1,0,0):[(-d,-d),(d,d),(-d,d),(d,-d)]}
        for nrm,ps in F.items():
            N=Vector(nrm); U=Vector((0,0,1)) if nrm[2]==0 else Vector((1,0,0)); V=N.cross(U)
            for u,v in ps: p=R@(N*(h-0.02*s)+U*u+V*v)+Vector(c); q=(R@N).to_track_quat('Z','Y').to_euler(); cyl(0.095*s,0.05*s,tuple(p),'z',m.white if ma!=m.white else m.black,0.01,rot=tuple(q))
    die((-0.45,0,0),(0.1,0,0.15),m.red,1.15); die((0.75,-0.1,0.28),(0.5,0.25,0.75),m.white,0.95)
def road(m,l=0):
    q=lambda k:[(-1.15,-1.0),(1.15,-1.0),(0.42,1.0),(-0.42,1.0)]; extrude(q(0),0.10,(0,0,0),m.black,0.03,(0.62,0,0)); R=Matrix.Rotation(0.62,3,'X')
    for y0,y1,w in((-0.92,-0.52,0.085),(-0.30,0.02,0.065),(0.20,0.45,0.05),(0.60,0.78,0.04)): extrude([(-w,y0),(w,y0),(w*0.85,y1),(-w*0.85,y1)],0.02,tuple(R@Vector((0,0,0.085))),m.yellow,0.004,(0.62,0,0))
    for s in(-1,1): extrude([(s*1.08,-0.98),(s*1.00,-0.98),(s*0.355,0.98),(s*0.40,0.98)][::s],0.02,tuple(R@Vector((0,0,0.085))),m.white,0.004,(0.62,0,0))
def calendar(m,l=0):
    box((1.8,0.20,1.65),(0,0,-0.08),m.white,0.07); box((1.84,0.24,0.46),(0,0,0.66),m.red,0.07); [ (cyl(0.055,0.42,(x,-0.05,0.95),'z',m.steel,0.02)) for x in(-0.5,0.5)]
    for r in range(3):
        for c in range(4): 
            if(r,c)!=(1,2): box((0.22,0.04,0.20),(-0.60+c*0.40,-0.11,0.20-r*0.37),m.cast,0.02)
    extrude([(0.42*math.cos(a)*(1 if i%2==0 else 0.45),0.42*math.sin(a)*(1 if i%2==0 else 0.45)) for i,a in enumerate([PI/2+i*PI/5 for i in range(10)])],0.10,(0.22,-0.18,-0.17),m.gold,0.02,(PI/2,0,0))
def watch(m,l=0):
    r90=(PI/2,0,0); extrude(ring(0.98,80),0.34,(0,0.05,0),m.gold,0.06,r90,[ring(0.84,80)]); cyl(0.90,0.18,(0,0.10,0),'y',m.white,0); cyl(0.13,0.26,(0,0.05,1.14),'z',m.gold,0.02); cyl(0.20,0.16,(0,0.05,1.33),'z',m.gold,0.03,20); q=0.72; cyl(0.09,0.26,(1.12*math.sin(q),0.05,1.12*math.cos(q)),'z',m.gold,0.02,rot=(0,q,0))
    for i in range(12): a=2*PI*i/12; box((0.16 if i%3==0 else 0.09,0.03,0.05),(0.70*math.cos(a),0.0,0.70*math.sin(a)),m.black,0.004,(0,-a,0))
    extrude([(-0.14,-0.05),(0.64,-0.015),(0.64,0.015),(-0.14,0.05)],0.03,(0,-0.05,0),m.red,0.01,(PI/2,-0.85,0)); cyl(0.08,0.10,(0,-0.05,0),'y',m.dark,0.02)
def sliders(m,l=0):
    box((2.0,0.22,1.7),(0,0.12,0),m.dark,0.10)
    for z,k,c in((0.50,0.35,m.red),(0.0,-0.45,m.yellow),(-0.50,0.10,m.blue)): box((1.6,0.06,0.09),(0,0.0,z),m.black,0.02); box((1.6*0.5+k*0.8,0.07,0.09),(-0.8+(0.8+k*0.8)/2,-0.01,z),c,0.02); cyl(0.17,0.26,(k*0.8,-0.10,z),'y',m.steel,0.04); cyl(0.07,0.28,(k*0.8,-0.11,z),'y',c,0.01)
def magic(m,l=0):
    d=Matrix.Rotation(0.8,3,'Y'); cyl(0.085,1.75,tuple(d@Vector((0,0,-0.45))),'z',m.black,0.02,rot=(0,0.8,0)); cyl(0.095,0.30,tuple(d@Vector((0,0,0.50))),'z',m.white,0.02,rot=(0,0.8,0)); cyl(0.095,0.18,tuple(d@Vector((0,0,-1.28))),'z',m.white,0.02,rot=(0,0.8,0))
    def star(c,r,k=4): extrude([(r*(1 if i%2==0 else 0.30)*math.cos(a),r*(1 if i%2==0 else 0.30)*math.sin(a)) for i,a in enumerate([PI/2+i*PI/k for i in range(2*k)])],0.10*r/0.6,c,m.gold,0.02,(PI/2,0,0))
    star((0.82,-0.1,0.72),0.62,5) ; star((0.05,-0.1,1.05),0.26); star((1.30,-0.1,-0.10),0.24); star((0.25,-0.1,0.15) if False else (1.45,-0.1,1.25),0.18)
def disk(m,l=0):
    extrude([(-0.95,-0.95),(0.95,-0.95),(0.95,0.70),(0.70,0.95),(-0.95,0.95)],0.14,(0,0,0),m.blue,0.05,(PI/2,0,0)); box((1.05,0.10,0.62),(0.0,-0.07,0.64),m.steel,0.02); box((0.22,0.03,0.42),(0.26,-0.13,0.64),m.black,0.01); box((1.35,0.06,0.82),(0,-0.10,-0.48),m.white,0.02); [box((1.05,0.02,0.05),(0,-0.14,-0.28-i*0.20),m.cast,0) for i in range(3)]
def question(m,l=0):
    cyl(1.0,0.30,(0,0.1,0),'y',m.blue,0.07,80); pts=[(0.36*math.cos(a),-0.12,0.28+0.34*math.sin(a)) for a in[math.radians(170-i*22) for i in range(10)]]+[(0.05,-0.12,-0.12),(0.0,-0.12,-0.28)]; tube(pts,0.10,m.white); bpy.ops.mesh.primitive_uv_sphere_add(radius=0.125,location=(0,-0.12,-0.58)); fin(bpy.context.object,m.white)
def download(m,l=0):
    extrude([(-0.20,1.0),(0.20,1.0),(0.20,0.15),(0.58,0.15),(0,-0.55),(-0.58,0.15),(-0.20,0.15)],0.26,(0,0,0),m.green,0.06,(PI/2,0,0)); extrude([(-1.0,-0.35),(-0.78,-0.35),(-0.78,-0.80),(0.78,-0.80),(0.78,-0.35),(1.0,-0.35),(1.0,-1.02),(-1.0,-1.02)],0.40,(0,0,0),m.steel,0.04,(PI/2,0,0))
def power(m,l=0):
    cyl(1.0,0.26,(0,0.12,0),'y',m.dark,0.07,80); tube([(0.52*math.cos(a),-0.08,0.52*math.sin(a)-0.04) for a in[math.radians(125+i*14.5) for i in range(20)]],0.085,m.red); tube([(0,-0.08,0.12),(0,-0.08,0.70)],0.085,m.red)
def wing(m,l=0):
    prof=[(-0.55,0.0),(-0.50,0.10),(-0.2,0.14),(0.25,0.08),(0.55,0.0),(0.2,0.0),(-0.2,0.02)]
    extrude(prof,2.6,(0,0,0.55),m.carbon,0.01,(PI/2,0,PI/2) if False else (PI/2,0.10,PI/2)); 
    for x in(-1.33,1.33): extrude([(-0.62,-0.22),(0.62,-0.18),(0.62,0.34),(-0.50,0.34)],0.05,(x,0,0.52),m.red,0.02,(PI/2,0,PI/2))
    for x in(-0.55,0.55): extrude([(-0.35,-1.0),(0.15,-1.0),(0.12,-0.45),(0.25,0.0),(-0.10,0.0),(-0.12,-0.4)],0.06,(x,0,0.55),m.steel,0.015,(PI/2,0,PI/2)); box((0.18,0.75,0.05),(x,0,-0.47),m.steel,0.01)
def car(m,l=0):
    # Racing steering wheel: the icon of "car"
    r90=(PI/2,0,0); tube([(1.0*math.cos(a),0,(0.92 if math.sin(a)>-0.55 else 0.80)*math.sin(a)) for a in[2*PI*i/40 for i in range(40)]],0.125,m.black,cyclic=True)
    for a in(0,PI,-PI/2): extrude([(0.10,-0.15),(0.92,-0.10),(0.92,0.10),(0.10,0.15)],0.07,(0,0.02,0),m.steel,0.02,(PI/2,-a,0),[ring(0.055,18,0,(0.45,0)),ring(0.045,18,0,(0.65,0))])
    cyl(0.34,0.14,(0,-0.02,0),'y',m.dark,0.04); cyl(0.20,0.20,(0,-0.05,0),'y',m.red,0.04); [cyl(0.03,0.18,(0.27*math.cos(a),-0.02,0.27*math.sin(a)),'y',m.steel,0.005,6) for a in[2*PI*i/6 for i in range(6)]]
    tube([(1.0*math.cos(a),0,0.92*math.sin(a)) for a in[math.radians(82+i*2) for i in range(9)]],0.133,m.yellow)
def rims(m,l=0):
    r90=(PI/2,0,0)
    for (cx,cy,cz),ma,k in(((0.62,0.75,0.12),m.steel,10),((-0.30,0,0),m.gold,6)):
        lathe([(1.0,-0.42),(0.95,-0.46),(0.90,-0.40),(0.84,-0.10),(0.80,0.30),(0.92,0.42),(1.0,0.44),(1.0,0.38),(0.90,0.30),(0.90,-0.30),(1.0,-0.36),(1.0,-0.42)],(cx,cy,cz),m=ma if ma==m.steel else m.alu,rot=r90)
        for i in range(k): a=2*PI*i/k; extrude([(0.10,-0.12),(0.86,-0.075 if k>6 else -0.13),(0.86,0.075 if k>6 else 0.13),(0.10,0.12)],0.09,(cx,cy-0.12,cz),ma,0.025,(PI/2,-a,0))
        cyl(0.22,0.18,(cx,cy-0.16,cz),'y',ma,0.03); cyl(0.11,0.20,(cx,cy-0.20,cz),'y',m.dark,0.03); [cyl(0.035,0.16,(cx+0.165*math.cos(a),cy-0.18,cz+0.165*math.sin(a)),'y',m.dark,0.005,6) for a in[2*PI*i/5 for i in range(5)]]
def head(m,l):
    ma=[m.iron,m.cast,m.alu,m.steel][l]; sp=[m.dark,m.steel,m.red,m.gold][l]; v=[m.dark,m.steel,m.steel,m.gold][l]
    box((3.0,1.15,0.62),(0,0,0),ma,0.05); box((3.05,1.2,0.07),(0,0,-0.34),m.copper if l<2 else m.dark,0.01); box((3.0,0.10,0.34),(0,-0.60,0.30),ma,0.03); box((3.0,0.10,0.34),(0,0.60,0.30),ma,0.03)
    R=0.20+0.02*l
    for i in range(4):
        x=-1.08+i*0.72; cyl(R+0.05,0.14,(x,-0.60,-0.02),'y',[m.iron,m.copper,m.copper,m.gold][l],0.015); cyl(R,0.16,(x,-0.61,-0.02),'y',m.black,0)
        for y in(-0.26,0.26):
            for k in range(5): tor(0.135,0.026,(x,y,0.36+k*0.062),'z',sp)
            cyl(0.13,0.05,(x,y,0.69),'z',v,0.012,40); cyl(0.045,0.08,(x,y,0.74),'z',m.steel,0.01,24)
    if l>=2:
        for y in(-0.26,0.26):
            cyl(0.075,3.2,(0,y,0.86),'x',m.steel,0.01)
            for i in range(4): extrude([(0.13*math.cos(a)+(0.07 if math.cos(a)>0.6 else 0),0.13*math.sin(a)) for a in[2*PI*q/28 for q in range(28)]],0.15,(-1.08+i*0.72,y,0.88),m.steel,0.012,(PI/2+i*1.3,0,PI/2))
    if l==3:
        for i in range(7): box((0.05,1.18,0.03),(-1.32+i*0.44,0,-0.10),m.dark,0)
def stroke(m,l):
    ma=[m.iron,m.cast,m.dark,m.alu][l]; lin=[m.dark,m.steel,m.steel,m.gold][l]; R=0.27+0.018*l
    box((3.0,1.10,1.15),(0,0,-0.2),ma,0.05); box((3.05,1.30,0.16),(0,0,-0.82),ma,0.03)
    for i in range(4):
        x=-1.08+i*0.72; tor(R+0.015,0.03,(x,0,0.385),'z',lin); cyl(R,0.02,(x,0,0.38),'z',m.black,0); box((0.50,0.06,0.62),(x,-0.56,-0.18),[m.dark,m.dark,m.red,m.steel][l],0.03); cyl(0.05,0.08,(x,-0.60,0.02),'y',m.steel,0.01,6); cyl(0.05,0.08,(x,-0.60,-0.38),'y',m.steel,0.01,6)
        if l>0 and i in((1,) if l==1 else (0,2) if l==2 else (0,1,2,3)):
            h=0.46+(0.30 if i%2==0 or l==1 else 0.10)*(1 if l<3 else 1.15); cyl(R-0.02,0.44,(x,0,h),'z',m.alu,0.03); [tor(R-0.025,0.013,(x,0,h+0.05+q*0.06),'z',m.dark) for q in range(3)]
    cyl(0.36,0.16,(-1.58,0,-0.42),'x',m.steel,0.02); cyl(0.13,0.24,(-1.62,0,-0.42),'x',m.gold if l>1 else m.dark,0.02,24)
def plug(m,x,y,s,tip,rot=(0.0,0.42,0)):
    D=Matrix.Rotation(rot[1],3,'Y'); P=lambda z:tuple(Vector((x,y,0))+D@Vector((0,0,z*s)))
    lathe([(a*s,b*s) for a,b in[(0,1.35),(0.09,1.35),(0.12,1.28),(0.12,1.12),(0.17,1.08),(0.19,0.90),(0.17,0.84),(0.20,0.78),(0.18,0.72),(0.22,0.66),(0.20,0.60),(0.25,0.30),(0,0.30)]],(x,y,0),m=m.white,rot=rot); cyl(0.13*s,0.26*s,P(1.36),m=m.steel,bevel=0.02,rot=rot,v=32)
    cyl(0.40*s,0.34*s,P(0.16),m=m.steel,bevel=0.03,rot=rot,v=6); cyl(0.33*s,0.12*s,P(-0.06),m=m.steel,bevel=0.02,rot=rot); [tor(0.235*s,0.03*s,P(-0.18-k*0.075),m=m.cast,rot=rot) for k in range(8)]; cyl(0.23*s,0.62*s,P(-0.44),m=m.cast,bevel=0,rot=rot)
    cyl(0.07*s,0.16*s,P(-0.80),m=tip,bevel=0.01,rot=rot,v=24); tube([P(-0.74+0.0)[:0] or tuple(Vector((x,y,0))+D@Vector((0.20*s,0,-0.72*s))),tuple(Vector((x,y,0))+D@Vector((0.21*s,0,-0.92*s))),tuple(Vector((x,y,0))+D@Vector((0.12*s,0,-1.00*s))),tuple(Vector((x,y,0))+D@Vector((-0.04*s,0,-1.00*s)))],0.04*s,m.steel)
def ignition(m,l):
    if l==0: plug(m,0,0,1.0,m.dark)
    elif l==1: plug(m,-0.42,0.2,1.0,m.gold); plug(m,0.42,-0.2,1.0,m.gold)
    elif l==2:
        for x,y in((-0.62,0.35),(0.10,0.0),(0.82,-0.35)):
            box((0.62,0.52,0.42),(x,y,0.85),m.black,0.07); box((0.44,0.34,0.10),(x,y,1.08),m.red,0.03); cyl(0.17,0.95,(x,y,0.18),'z',m.black,0.03); [tor(0.175,0.028,(x,y,0.42-k*0.14),'z',m.rubber) for k in range(5)]; cyl(0.12,0.22,(x,y,-0.38),'z',m.steel,0.02,6); box((0.20,0.22,0.18),(x+0.28,y-0.22,0.86),m.dark,0.02)
    else:
        box((2.1,1.3,0.55),(0,0,0),m.red,0.08); [box((0.05,1.22,0.10),(-0.88+i*0.22,0,0.31),m.red,0.015) for i in range(9)]; box((2.3,1.34,0.08),(0,0,-0.28),m.steel,0.02)
        for i,c in enumerate((m.yellow,m.blue,m.white,m.red)): x=-0.60+i*0.40; cyl(0.10,0.14,(x,-0.70,-0.02),'y',m.black,0.02); tube([(x,-0.72,-0.02),(x,-1.05,-0.02),(x-0.12,-1.25,-0.35),(x-0.35,-1.35,-0.62),(x-0.75,-1.38,-0.66)],0.055,c)
        cyl(0.06,0.04,(0.88,-0.66,0.12),'y',m.led,0.01,20)
def ribbed(m,c,r,w,ma,hub,spokes=5):
    lathe([(r*0.80,-w/2),(r*1.03,-w/2),(r*1.03,-w*0.42),*[(r*(1.0 if k%2 else 0.94),-w*0.40+w*0.80*k/10) for k in range(11)],(r*1.03,w*0.42),(r*1.03,w/2),(r*0.80,w/2),(r*0.80,-w/2)],c,m=ma,rot=(PI/2,0,0))
    for i in range(spokes): a=2*PI*i/spokes; extrude([(0,-r*0.13),(r*0.86,-r*0.10),(r*0.86,r*0.10),(0,r*0.13)],w*0.45,c,ma,0.012,(PI/2,-a,0))
    cyl(r*0.30,w*0.9,c,'y',hub,0.02); cyl(r*0.12,w*1.05,c,'y',m.dark,0.01,6)
def belt(m,cs):
    """Outer tangent loop around circles given clockwise as (x,z,r)"""
    pts=[]
    n=len(cs)
    for i in range(n):
        x0,z0,r0=cs[i-1]; x1,z1,r1=cs[i]; x2,z2,r2=cs[(i+1)%n]
        def tang(ax,az,ar,bx,bz,br): d=math.hypot(bx-ax,bz-az); return math.atan2(bz-az,bx-ax)+PI/2+math.asin((br-ar)/d) if d else 0
        a=tang(x0,z0,r0,x1,z1,r1); b=tang(x1,z1,r1,x2,z2,r2)
        while b>a: b-=2*PI
        for k in range(17): t=a+(b-a)*k/16; pts.append((x1+r1*math.cos(t),0,z1+r1*math.sin(t)))
    for q in range(-2,3):
        o=tube([(x,q*0.065,z) for x,y,z in pts],0.04,m.rubber,cyclic=True,res=2)
def pulleys(m,l):
    if l<2:
        ma=m.dark if l==0 else m.alu; hub=m.iron if l==0 else m.blue; c=((-0.55,-0.45,0.72),(0.10,0.80,0.42),(0.95,0.05,0.36))
        for x,z,r in c: ribbed(m,(x,0,z),r,0.34,ma,hub,5 if l else 3)
        belt(m,[(x,z,r*1.02) for x,z,r in c])
    elif l==2:
        lathe([(0,0.36),(0.62,0.36),(0.74,0.28),(0.78,0.10),(0.78,-0.16),(0.70,-0.26),(0,-0.26)],(0,0,0),m=m.alu,rot=(PI/2,0,0)); cyl(0.26,0.62,(0.62,0,0.42),'z',m.alu,0.03); cyl(0.30,0.12,(0.62,0,0.72),'z',m.alu,0.03); cyl(0.21,0.02,(0.62,0,0.785),'z',m.black,0); cyl(0.26,0.46,(0,-0.52,0),'y',m.alu,0.03); cyl(0.20,0.02,(0,-0.755,0),'y',m.black,0)
        cyl(0.46,0.75,(0,0.60,0),'y',m.black,0.06); cyl(0.47,0.12,(0,0.42,0),'y',m.blue,0.02); [cyl(0.06,0.10,(0.64*math.cos(a),-0.36,0.64*math.sin(a)),'y',m.steel,0.01,6) for a in[2*PI*i/6 for i in range(6)]]; tube([(-0.2,0.85,0.38),(-0.55,0.9,0.75),(-1.05,0.6,0.7),(-1.15,0.2,0.35)],0.05,m.red)
    else:
        box((1.75,1.0,1.05),(0,0,0),m.black,0.07); box((1.78,1.03,0.20),(0,0,0.56),m.carbon,0.05); box((1.2,0.03,0.42),(0,-0.51,-0.05),m.yellow,0.01); extrude([(-0.10,0.24),(0.14,0.24),(0.02,0.03),(0.16,0.03),(-0.12,-0.26),(-0.03,-0.04),(-0.16,-0.04)],0.03,(0,-0.535,-0.05),m.black,0.004,(PI/2,0,0))
        for x,c in((-0.58,m.red),(0.58,m.blue)): cyl(0.12,0.20,(x,-0.1,0.74),'z',m.steel,0.02); box((0.34,0.34,0.13),(x,-0.1,0.80),c,0.03); tube([(x,-0.1,0.84),(x*1.25,-0.2,1.15),(x*1.9,-0.3,1.05),(x*2.1,-0.35,0.5)],0.07,c)
def gate(m,c,s,ma,cap):
    P=lambda z:(c[0],c[1],c[2]+z*s)
    cyl(0.30*s,0.40*s,P(-0.45),'z',m.steel,0.02); cyl(0.44*s,0.10*s,P(-0.66),'z',m.steel,0.02); cyl(0.22*s,0.50*s,(c[0]+0.34*s,c[1],c[2]-0.42*s),'x',m.steel,0.02); cyl(0.32*s,0.08*s,(c[0]+0.60*s,c[1],c[2]-0.42*s),'x',m.steel,0.02); cyl(0.16*s,0.02,(c[0]+0.645*s,c[1],c[2]-0.42*s),'x',m.black,0)
    for k in range(4): cyl(0.40*s,0.035*s,P(-0.20+k*0.085),'z',ma,0.006)
    cyl(0.30*s,0.34*s,P(-0.06),'z',ma,0); cyl(0.52*s,0.22*s,P(0.26),'z',ma,0.04); lathe([(0.52*s,0.0),(0.50*s,0.20*s),(0.36*s,0.34*s),(0,0.36*s)],P(0.37),m=cap); [cyl(0.05*s,0.12*s,(c[0]+0.45*s*math.cos(a),c[1]+0.45*s*math.sin(a),c[2]+0.40*s),'z',m.dark,0.006,6) for a in[2*PI*i/6 for i in range(6)]]
def runners(m,ma,flange,r=0.15,twin=False):
    box((3.0,0.10,0.55),(0,0.55,0),flange,0.03)
    ends=[]
    for i in range(4):
        x=-1.08+i*0.72; a=PI/4+i*PI/2; e=((0.36 if (i in(0,2)) else -0.36) if twin else 0.14*math.cos(a),-1.02,-0.92) if twin else (0.15*(1 if i in(0,3) else -1)*(1 if i<2 else -1)*(-1)**i if False else 0.16*(1 if i>1 else -1),-1.02+(0.14 if i%3==0 else -0.14),-0.95)
        if twin: e=((0.30 if i in(1,2) else -0.30)+(0.12 if i>1 else -0.12),-1.0,-0.95)
        cyl(r*1.35,0.12,(x,0.48,0),'y',ma,0.02); tube([(x,0.5,0),(x,-0.05,0.02),(x*0.95,-0.62,0.10 if i in(1,2) else 0.22),(x*0.55,-1.0,-0.05),(e[0],e[1],-0.52),e],r,ma)
def wastegate(m,l):
    if l==0:
        box((3.0,0.10,0.55),(0,0.55,0),m.iron,0.03); tube([(-1.25,-0.05,0),(-0.5,-0.12,0),(0.5,-0.12,0),(1.25,-0.05,0)],0.27,m.iron)
        for i in range(4): cyl(0.21,0.55,(-1.08+i*0.72,0.25,0),'y',m.iron,0.03)
        cyl(0.27,0.50,(0,-0.25,-0.30),'z',m.iron,0.03); box((0.85,0.75,0.12),(0,-0.25,-0.56),m.iron,0.04); cyl(0.20,0.02,(0,-0.25,-0.63),'z',m.black,0)
    elif l==1: gate(m,(0,0,0),1.5,m.alu,m.blue)
    elif l==2: runners(m,m.burnt,m.steel); box((0.85,0.80,0.12),(0,-1.02,-1.0),m.steel,0.03); gate(m,(0.95,-0.85,-0.45),0.62,m.dark,m.red)
    else: runners(m,m.steel,m.steel,0.155,True); box((1.35,0.62,0.13),(0,-1.0,-1.02),m.gold,0.03); [gate(m,(x,-1.0,-0.42),0.58,m.alu,m.gold) for x in(-1.15,1.15)]
def water(m,l):
    if l==0: cyl(0.55,1.2,(0,0,0),'z',m.dark,0.12); cyl(0.24,0.20,(0,0,0.70),'z',m.black,0.03); box((0.7,0.05,0.12),(0,-0.55,0.05),m.iron,0.02,(0,0.7,0)); box((0.7,0.05,0.12),(0,-0.56,0.05),m.iron,0.02,(0,-0.7,0)); return
    box((1.35,0.95,1.35),(-0.25,0.15,0),m.blue,0.16); cyl(0.25,0.18,(-0.45,0.15,0.76),'z',m.black,0.03); [box((1.38,0.98,0.04),(-0.25,0.15,z),m.white,0.02) for z in(-0.30,0.10)]
    lathe([(0,0.40),(0.10,0.24),(0.20,0.04),(0.23,-0.10),(0.18,-0.24),(0,-0.31)],(-0.25,-0.36,0.02),m=m.white,rot=(0,0,0))
    if l==1: tube([(0.35,-0.1,-0.5),(0.85,-0.2,-0.55),(1.05,-0.4,0.0),(0.95,-0.6,0.55)],0.06,m.dark); cyl(0.12,0.34,(0.95,-0.62,0.72),'z',m.gold,0.02,6); cyl(0.07,0.22,(0.95,-0.62,0.98),'z',m.gold,0.02)
    elif l==2: cyl(0.30,0.95,(1.0,-0.2,-0.15),'z',m.dark,0.05); cyl(0.31,0.16,(1.0,-0.2,0.18),'z',m.gold,0.02); cyl(0.20,0.18,(1.0,-0.2,0.42),'z',m.steel,0.03); tube([(0.45,0.0,-0.55),(0.75,-0.25,-0.85),(1.0,-0.2,-0.75),(1.0,-0.2,-0.55)],0.07,m.red); tube([(1.0,-0.2,0.5),(1.0,-0.25,0.95),(0.55,-0.4,1.15),(0.15,-0.6,1.0)],0.06,m.red); cyl(0.11,0.30,(0.02,-0.65,0.92),'x',m.gold,0.02,6)
    else:
        cyl(0.11,2.7,(0.1,-0.85,-0.35),'x',m.gold,0.03)
        for i in range(4): x=-0.95+i*0.70; cyl(0.13,0.16,(x,-0.85,-0.50),'z',m.steel,0.02,6); cyl(0.08,0.34,(x,-0.85,-0.72),'z',m.steel,0.02); cyl(0.045,0.12,(x,-0.85,-0.94),'z',m.led,0.01,20)
        tube([(0.45,0.0,0.4),(1.2,-0.1,0.5),(1.65,-0.5,0.2),(1.45,-0.85,-0.35)],0.06,m.red)
def joint(m,x,ma,s=1):
    for q in(-1,1): extrude([(-0.30*s,-0.16*s),(0.12*s,-0.16*s),(0.12*s,0.16*s),(-0.30*s,0.16*s)],0.08*s,(x,q*0.27*s,0),ma,0.02,(PI/2,0,0))
    cyl(0.10*s,0.72*s,(x,0,0),'y',m.steel,0.02,32); cyl(0.10*s,0.62*s,(x,0,0),'z',m.steel,0.02,32)
def driveshaft(m,l):
    if l==1:
        for y,z in((0.0,0.0),):
            cyl(0.13,2.3,(0,y,z),'x',m.steel,0.02)
            for q in(-1,1):
                lathe([(0.16,0.0),(0.30,0.05),(0.24,0.12),(0.36,0.19),(0.29,0.26),(0.42,0.34),(0.35,0.41),(0.46,0.50),(0,0.50)],(q*0.75,y,z),m=m.rubber,rot=(0,q*PI/2,0)); cyl(0.48,0.42,(q*1.45,y,z),'x',m.steel,0.05); cyl(0.17,0.60,(q*1.85,y,z),'x',m.steel,0.02); [box((0.50,0.03,0.05),(q*1.90,y+0.17*math.cos(a),z+0.17*math.sin(a)),m.dark,0,(a,0,0)) for a in[2*PI*i/14 for i in range(14)]]
        return
    ma=[m.iron,None,m.steel,m.carbon][l]; e=[m.iron,None,m.gold,m.alu][l]; r=[0.24,0,0.30,0.36][l]
    cyl(r,2.7,(0,0,0),'x',ma,0.02); [cyl(r*1.08,0.22,(q*1.32,0,0),'x',e,0.03) for q in(-1,1)]; [cyl(r*0.9,0.30,(q*1.50,0,0),'x',e,0.05,64,r*1.0) for q in(-1,1)]
    if l==3: [tor(r+0.002,0.012,(-1.1+i*0.2,0,0),'x',m.dark,rot=(0,PI/2,0.35*(1 if i%2 else -1))) for i in range(12)]
    for q in(-1,1): joint(m,q*1.88,e,0.95); extrude(ring(0.42,48),0.12,(q*2.18,0,0),e,0.02,(0,PI/2,0),[ring(0.12,24)])
def rodend(m,p,d,s,c):
    p=Vector(p); d=Vector(d).normalized(); q=d.to_track_quat('Z','Y').to_euler(); cyl(0.09*s,0.40*s,tuple(p+d*0.30*s),m=m.steel,bevel=0.01,rot=q,v=24); extrude(ring(0.24*s,40),0.16*s,tuple(p),c,0.03,(PI/2,0,0),[ring(0.13*s,30)]); cyl(0.15*s,0.24*s,tuple(p),'y',m.steel,0.05,32); cyl(0.06*s,0.27*s,tuple(p),'y',m.black,0,20)
def bars(m,l):
    if l<2:
        for (x,y,z),s in(((-0.45,0.3,-0.1),1.0),((0.55,-0.3,0.1),1.0)):
            extrude(ring(0.62*s,72),0.78*s,(x,y,z),m.iron if l==0 else m.steel,0.04,(PI/2,0,0),[ring(0.52*s,72)]); extrude(ring(0.53*s,72),0.88*s,(x,y,z),m.rubber if l==0 else m.red,0.05,(PI/2,0,0),[ring(0.24*s,48)]); extrude(ring(0.25*s,48),1.0*s,(x,y,z),m.cast if l==0 else m.gold,0.02,(PI/2,0,0),[ring(0.13*s,32)])
    elif l==2:
        for y in(-0.45,0.45):
            tube([(-1.5,y,0.32),(1.4,y,0.0)],0.11,m.red); tube([(-1.5,y,-0.42),(1.4,y,0.0)],0.11,m.red); tube([(-0.6,y,0.22),(-0.6,y,-0.26)],0.08,m.red); box((0.14,0.20,1.05),(-1.55,y,-0.05),m.steel,0.03); rodend(m,(1.75,y,0),(-1,0,0),1.1,m.gold)
    else:
        for y,z,c in((-0.55,-0.45,m.blue),(0.45,-0.45,m.blue),(-0.35,0.42,m.blue),(0.60,0.42,m.blue)):
            tube([(-1.2,y,z),(1.2,y,z)],0.13,c); rodend(m,(-1.72,y,z),(1,0,0),1.15,m.gold); rodend(m,(1.72,y,z),(-1,0,0),1.15,m.gold)
        for y in(-0.42,): box((0.10,1.5,1.35),(1.98,0.05,0),m.steel,0.04)
def undertray(m,l):
    R=(0,0,0); ma=[m.iron,m.black,m.alu,m.carbon][l]
    if l==0:
        for y in(-0.75,0.75): box((3.2,0.16,0.14),(0,y,0),m.iron,0.03)
        for x in(-1.3,-0.3,0.9): box((0.16,1.6,0.12),(x,0,0),m.iron,0.03)
        tube([(-1.6,0.25,0.16),(-0.6,0.2,0.16),(0.3,-0.2,0.18),(1.5,-0.2,0.18)],0.11,m.cast); cyl(0.26,0.75,(-1.05,0.25,0.18),'x',m.cast,0.05); return
    pl=[(-1.7,-0.95),(1.15,-0.95),(1.70,-0.55),(1.70,0.55),(1.15,0.95),(-1.7,0.95)]
    if l==1:
        extrude([(-0.3,-0.95),(1.15,-0.95),(1.70,-0.55),(1.70,0.55),(1.15,0.95),(-0.3,0.95)],0.07,(-0.6,0,0),ma,0.02)
        for i in range(5): box((0.10,1.05,0.10),(-0.45+i*0.26,0,0.07),m.dark,0.03,(0,0.5,0))
        [cyl(0.06,0.06,(x-0.6,y,0.06),'z',m.steel,0.01,6) for x,y in((-0.15,-0.8),(-0.15,0.8),(1.05,-0.8),(1.05,0.8),(1.55,0))]
    else:
        extrude(pl,0.06,(0,0,0),ma,0.02); [cyl(0.05,0.05,(x,y,0.05),'z',m.steel if l==3 else m.dark,0.01,20) for x in(-1.5,-0.9,-0.3,0.3,0.9) for y in(-0.83,0.83)]
        if l==2: [box((2.5,0.05,0.05),(-0.25,y,0.05),m.steel,0.02) for y in(-0.45,-0.15,0.15,0.45)]
        else:
            box((0.95,1.90,0.06),(-2.12,0,0.20),ma,0.02,(0,0.42,0)); [extrude([(-2.60,0.40),(-1.55,-0.02),(-1.55,0.16),(-2.60,0.78)],0.04,(0,y,0),m.red if abs(y)>0.9 else m.carbon,0.01,(PI/2,0,0)) for y in(-0.95,-0.48,0,0.48,0.95)]; extrude([(1.0,-0.35),(1.45,0.0),(1.0,0.35),(1.18,0.0)],0.03,(-0.5,0,0.05),m.red,0.005)
def shifter(m,l):
    box((1.15,0.85,0.20),(0,0,-1.0),[m.dark,m.alu,m.dark,m.carbon][l],0.05); [cyl(0.06,0.08,(x,y,-0.88),'z',m.steel,0.01,6) for x in(-0.46,0.46) for y in(-0.30,0.30)]
    if l==0:
        lathe([(0.42,-0.90),(0.36,-0.72),(0.40,-0.62),(0.29,-0.48),(0.32,-0.38),(0.20,-0.24),(0.22,-0.16),(0.09,-0.06)],m=m.rubber); cyl(0.065,1.7,(0,0,0.15),'z',m.iron,0.01,32); lathe([(0,1.42),(0.16,1.38),(0.26,1.24),(0.28,1.10),(0.22,0.94),(0.12,0.86),(0,0.86)],m=m.black)
    elif l==1:
        lathe([(0.40,-0.90),(0.40,-0.62),(0.24,-0.50),(0.10,-0.44)],m=m.steel); cyl(0.075,1.0,(0,0,-0.10),'z',m.steel,0.01,32); lathe([(0.27*math.sin(PI*i/24),0.62-0.27*math.cos(PI*i/24)) for i in range(25)],m=m.red); cyl(0.14,0.12,(0,0,0.34),'z',m.gold,0.02,40)
    elif l==2:
        box((0.75,0.55,0.55),(0,0,-0.68),m.steel,0.06); cyl(0.08,1.1,(0.02,0,0.0),'z',m.steel,0.01,32,rot=(0,0.12,0)); extrude([(-0.20,0.30),(0.18,0.30),(0.26,1.15),(0.50,1.28),(0.46,1.50),(-0.05,1.52),(-0.22,1.30)],0.30,(0,0,0),m.black,0.07,(PI/2,0,0)); cyl(0.09,0.12,(0.10,0,1.56),'z',m.red,0.02,32); tube([(0.0,0.1,0.30),(-0.35,0.15,0.1),(-0.5,0.1,-0.5),(-0.75,0.0,-0.9)],0.045,m.yellow)
    else:
        box((0.75,0.55,0.55),(0,0,-0.68),m.steel,0.06); cyl(0.08,1.2,(0,0,0.05),'z',m.steel,0.01,32); cyl(0.17,0.55,(0,0,0.85),'z',m.black,0.07); cyl(0.08,0.10,(0,0,1.15),'z',m.red,0.02,32)
        cyl(0.17,0.85,(0.62,-0.1,-0.30),'x',m.blue,0.04); [cyl(0.19,0.09,(0.62+q*0.40,-0.1,-0.30),'x',m.steel,0.02) for q in(-1,1)]; cyl(0.05,0.5,(0.12,-0.05,-0.30),'x',m.steel,0,20)
        cyl(0.28,1.05,(-0.95,0.1,-0.35),'z',m.red,0.10); cyl(0.12,0.22,(-0.95,0.1,0.28),'z',m.gold,0.02,24); tube([(-0.95,0.1,0.40),(-0.9,0,0.65),(-0.3,-0.35,0.45),(0.3,-0.25,0.0),(0.35,-0.12,-0.12)],0.04,m.steel)
def gearset(m,l):
    # One pair of gears: slanted teeth from the factory, straight ones after it
    r90=(PI/2,0,PI/2); w=0.62; a=[m.iron,m.steel,m.steel,m.gold][l]; b=[m.iron,m.steel,m.steel,m.steel][l]
    def wheel(x,z,n,r,ma,twist):
        k=9 if twist else 1
        for i in range(k): extrude(gear(n,r,0.13),w/k+0.004,(x-w/2+w*(i+0.5)/k,0,z),ma,0 if twist else 0.012,(PI/2+twist*(i-(k-1)/2)/k,0,PI/2))
        for q in(-1,1): extrude(ring(r*0.70,72),0.03,(x+q*(w/2+0.004),0,z),m.dark,0,r90,[ring(r*0.34,48)])
    t=0.42 if l==0 else 0
    pairs=[(0.0,0)] if l<2 else [(-0.42,0),(0.42,1)]
    for x,k in pairs:
        r1,r2=((0.52,1.02),(0.72,0.82))[k]; wheel(x,0.86,int(r1*26),r1,a,t); wheel(x,0.86-(r1+r2)+0.13,int(r2*26),r2,b,-t*r1/r2)
    L=2.0 if l<2 else 2.7
    cyl(0.19,L,(0,0,0.86),'x',m.steel,0.03); cyl(0.19,L,(0,0,-0.55),'x',m.steel,0.03)
    if l==3: [cyl(0.30,0.10,(q*1.0,0,z),'x',m.red,0.02) for q in(-1,1) for z in(0.86,-0.55)]
S=(-34,20); F=(-26,14)
ALL={}
def add(n,f,*a,v=S): ALL[n]=(lambda m,f=f,a=a:f(m,*a),v)
for i,s in enumerate(('stock','s1','s2','s3')):
    add('intake_'+s,intake,i,v=(-38,20)); add('exhaust_'+s,exhaust,i,v=(-28,20)); add('cam_'+s,cams,i,v=(-32,26)); add('internals_'+s,internals,i,v=(-32,16) if i<3 else (-38,20)); add('ecu_'+s,ecu,i,v=(-28,42)); add('weight_'+s,weight,i,v=(-36,20)); add('brakes_'+s,brakes,i,v=(-32,14)); add('clutch_'+s,clutch,i,v=(-38,16)); add('intercooler_'+s,cooler,i,v=(-24,18)); add('oil_cooler_'+s,oil,i,v=(-26,18)); add('fuel_cooler_'+s,fuel,i,v=(-28,24)); add('diff_'+s,diff,i,v=(-36,22))
for i,s in enumerate(('stock','s1','s2','s3')):
    add('head_'+s,head,i,v=(-30,30)); add('stroke_'+s,stroke,i,v=(-30,30)); add('ignition_'+s,ignition,i,v=(-20,14) if i<2 else (-28,22)); add('pulleys_'+s,pulleys,i,v=(-24,14) if i<2 else (-30,20)); add('wastegate_'+s,wastegate,i,v=(-30,24)); add('water_meth_'+s,water,i,v=(-22,18)); add('driveshaft_'+s,driveshaft,i,v=(-30,20)); add('bars_'+s,bars,i,v=(-32,20)); add('undertray_'+s,undertray,i,v=(-36,38)); add('shifter_'+s,shifter,i,v=(-28,14)); add('gearset_'+s,gearset,i,v=(-38,14))
for i,s in enumerate(('susp_stock','susp_s1','susp_s2')): add(s,coil,i,v=(-30,14))

# The dragster parts: the best shape of each kind, anodized in another colour for each step
STEP=[(0.05,0.30,0.85),(0.02,0.55,0.62),(0.10,0.55,0.16),(0.78,0.42,0.02),(0.85,0.16,0.02),(0.70,0.02,0.10),(0.42,0.05,0.62)]
def step(f,l,k,names):
    def draw(m,*a):
        c=mat('step%d'%k,STEP[k],0.85,0.26,0.6)
        for n in names: setattr(m,n,c)
        f(m,l)
    return draw
for i in range(7): add('stroke_s%d'%(i+4),step(stroke,3,i,('alu',)),0,v=(-30,30))
for i,k in enumerate((0,3,5)): add('head_s%d'%(i+4),step(head,3,k,('steel',)),0,v=(-30,30)); add('weight_s%d'%(i+4),step(weight,3,k,('gold',)),0,v=(-36,20))
for i,k in enumerate((0,5)): add('internals_s%d'%(i+4),step(internals,3,k,('steel',)),0,v=(-38,20))
for i,(s,k) in enumerate((('mega',0),('giant',3),('dragster',5))): add('fi_single_'+s,step(single,2,k,('gold',)),0,v=(-52,18)); add('fi_twin_'+s,step(twin,2,k,('blue',)),0,v=(-52,20)); add('fi_sc_'+s,step(blower,2,k,('dark',)),0,v=(-38,24))
add('clutch_s4',clutch,4,v=(-38,16)); add('clutch_s5',clutch,5,v=(-38,16))
add('wheelie_none',wheelie,0,v=(-40,24)); add('wheelie_s1',wheelie,1,v=(-40,24))
for i,s in enumerate(('tires_stock','tires_wet','tires_s1','tires_s2','tires_s3','tires_s4','tires_s5')): add(s,tyre,i,v=(-42,14))
for i,s in enumerate(('street','sport','pro')): add('fi_single_'+s,single,i,v=(-52,18)); add('fi_twin_'+s,twin,i,v=(-52,20))
add('fi_sc_roots',blower,0,v=(-38,24)); add('fi_sc_sport',blower,1,v=(-38,24)); add('fi_sc_pro',blower,2,v=(-38,24))
for i,s in enumerate(('nos_none','nos_50','nos_100','nos_200','nos_350')): add(s,nitro,i,v=(-22,14))
for n in(1,2,3,4): add('bottles_%d'%n,bottles,n,v=(-22,14))
for s,n,k in(('stock',5,'STOCK'),('h4_dog',4,'DOG'),('h5_close',5,'H'),('h6_sport',6,'H'),('s6_seq',6,'SEQ'),('d7_dct',7,'DCT'),('d8_dct',8,'DCT'),('a2_drag',2,'AUTO'),('a3_drag',3,'AUTO'),('a8_auto',8,'AUTO'),('a9_auto',9,'AUTO'),('a10_auto',10,'AUTO')): add('gearbox_'+s,gearbox,n,k,v=(-34,22))
for k in('FWD','RWD','AWD'): add('drive_'+k,drive,k,v=(-38,42))
for s,k,n in(('eng_i4','I',4),('eng_i5','I',5),('eng_i6','I',6),('eng_v6','V',6),('eng_v8','V',8),('eng_v10','V',10),('eng_v12','V',12),('eng_w16','W',16),('eng_b4','B',4),('eng_b6','B',6),('eng_r2','R',2),('eng_r4','R',4)): add(s,engine,k,n,v=(-40,26) if k!='R' else (-30,16))
def trophy(m,l=0):
    lathe([(0,0.95),(0.62,0.98),(0.70,1.0),(0.68,0.92),(0.62,0.45),(0.48,0.08),(0.26,-0.14),(0.12,-0.24),(0.09,-0.42),(0.17,-0.50),(0.09,-0.56),(0.12,-0.66),(0.42,-0.72),(0.44,-0.78),(0,-0.78)],m=m.gold)
    for s in(-1,1): tube([(s*0.62,0,0.82),(s*0.98,0,0.80),(s*1.04,0,0.42),(s*0.82,0,0.12),(s*0.46,0,0.06)],0.065,m.gold)
    box((0.98,0.98,0.30),(0,0,-0.93),m.black,0.05); box((0.50,0.03,0.15),(0,-0.50,-0.93),m.gold,0.01)
    extrude([((0.24 if i%2==0 else 0.10)*math.cos(PI/2+i*PI/5),(0.24 if i%2==0 else 0.10)*math.sin(PI/2+i*PI/5)) for i in range(10)],0.06,(0,-0.60,0.52),m.red,0.015,(PI/2-0.12,0,0))
def camera(m,l=0):
    box((2.0,0.62,1.20),(0,0.10,-0.08),m.black,0.12); box((2.02,0.64,0.34),(0,0.10,0.40),m.steel,0.08); box((0.72,0.56,0.30),(0.0,0.10,0.66),m.steel,0.09); cyl(0.15,0.16,(-0.68,0.10,0.64),'z',m.red,0.03,32); cyl(0.17,0.12,(0.66,0.10,0.62),'z',m.dark,0.03,32)
    cyl(0.60,0.30,(0,-0.30,-0.08),'y',m.dark,0.04,80); cyl(0.54,0.34,(0,-0.46,-0.08),'y',m.steel,0.03,80); cyl(0.46,0.10,(0,-0.62,-0.08),'y',m.dark,0.02,80); cyl(0.38,0.06,(0,-0.665,-0.08),'y',m.screen,0.01,80); tor(0.24,0.02,(0,-0.70,-0.08),'y',m.led); cyl(0.09,0.06,(0.74,-0.22,0.40),'y',m.yellow,0.01,24)
def moon(m,l=0):
    n=44; a0=math.radians(52); out=[(0.98*math.cos(a),0.98*math.sin(a)) for a in[a0+(2*PI-2*a0)*i/n for i in range(n+1)]]
    x,y=out[-1]; cx=0.42; r=math.hypot(out[0][0]-cx,out[0][1]); b0=math.atan2(out[0][1],out[0][0]-cx); inn=[(cx+r*math.cos(b),r*math.sin(b)) for b in[-b0-(2*PI-2*b0)*i/n for i in range(n+1)]]
    extrude(out+inn[1:-1],0.34,(-0.10,0,0),m.yellow,0.07,(PI/2,-0.45,0))
    for c,r in(((0.66,-0.1,0.42),0.34),((0.98,-0.1,-0.30),0.20),((0.40,-0.1,-0.22),0.15)): extrude([(r*(1 if i%2==0 else 0.42)*math.cos(PI/2+i*PI/5),r*(1 if i%2==0 else 0.42)*math.sin(PI/2+i*PI/5)) for i in range(10)],0.10,c,m.white,0.02,(PI/2,0,0))
def horn(m,l=0):
    for z,s,ma in((0.42,1.0,m.red),(-0.48,0.86,m.red)):
        lathe([(0.05*s,-0.95*s),(0.09*s,-0.60*s),(0.12*s,-0.1*s),(0.20*s,0.35*s),(0.36*s,0.68*s),(0.56*s,0.86*s),(0.58*s,0.90*s),(0.52*s,0.88*s),(0.32*s,0.66*s),(0.10*s,0.2*s),(0.0,0.0)],(0.12,0,z),'x',ma,rot=(0,PI/2,0)); tor(0.57*s,0.035*s,(0.12+0.88*s,0,z),'x',m.gold); cyl(0.26*s,0.20*s,(0.12-0.98*s,0,z),'x',m.steel,0.04,40)
    box((0.14,0.20,1.30),(-0.72,0.18,-0.04),m.dark,0.03); tube([(-1.0,0,0.42),(-1.25,0,0.2),(-1.22,0,-0.3),(-0.85,0,-0.48)],0.05,m.black)
def cog(m,l=0):
    def g(c,R,t,ma,d,off=0): 
        p=[]
        for i in range(t):
            a=2*PI*i/t+off; w=PI/t
            for q,rr in((-0.62,R*0.80),(-0.34,R),(0.34,R),(0.62,R*0.80)): p.append((rr*math.cos(a+q*w),rr*math.sin(a+q*w)))
        extrude(p,0.30,c,ma,0.035,(PI/2,0,0),[ring(R*0.34,40)]); extrude(ring(R*0.50,48),0.40,c,m.dark,0.02,(PI/2,0,0),[ring(R*0.36,40)])
    g((-0.28,0,0.18),0.98,10,m.steel,0); g((0.80,-0.06,-0.66),0.60,8,m.gold,0,0.2)
def key(m,l=0):
    R=(0,-0.75,0); D=Matrix.Rotation(-0.75,3,'Y'); P=lambda x,y,z:tuple(D@Vector((x,y,z)))
    extrude(ring(0.52,60),0.26,P(-0.62,0,0),m.black,0.08,(PI/2,-0.75,0),[ring(0.17,30,0,(-0.26,0))]); extrude(ring(0.24,48),0.32,P(-0.56,0,0),m.red,0.02,(PI/2,-0.75,0))
    box((1.45,0.12,0.24),P(0.52,0,0),m.steel,0.03,R); box((0.10,0.14,0.05),P(0.55,0,0.15),m.steel,0.01,R)
    for x,h in((0.30,0.12),(0.52,0.18),(0.74,0.10),(0.96,0.17)): box((0.13,0.11,h),P(x,0,-0.12-h/2+0.01),m.steel,0.015,R)
    tor(0.26,0.035,P(-1.02,0,0.0),'x',m.gold); extrude([(-0.22,-0.42),(0.22,-0.42),(0.22,0.30),(0.0,0.44),(-0.22,0.30)],0.05,(-1.02,-0.05,-1.05) if False else (-0.98,-0.05,-0.10),m.green,0.02,(PI/2,0.15,0))
for s,f,v in(('ui_wrench',wrench,(-10,8)),('ui_brush',spray,(-14,14)),('ui_car',car,(-24,14)),('ui_gauge',gauge,(-20,12)),('ui_folder',folder,(-22,16)),('ui_bulb',bulb,(-20,10)),('ui_tag',tag,(-18,12)),('ui_flag',flag,(-14,8)),('ui_dice',dice,(-24,22)),('ui_road',road,(0,24)),('ui_calendar',calendar,(-24,14)),('ui_clock',watch,(-22,12)),('ui_sliders',sliders,(-22,14)),('ui_magic',magic,(-10,8)),('ui_disk',disk,(-24,14)),('ui_question',question,(-24,12)),('ui_down',download,(-24,14)),('ui_power',power,(-22,12)),('ui_wing',wing,(-34,24)),('ui_rims',rims,(-28,14)),('ui_trophy',trophy,(-16,14)),('ui_camera',camera,(-26,18)),('ui_moon',moon,(-14,8)),('ui_horn',horn,(-30,16)),('ui_cog',cog,(-22,14)),('ui_key',key,(-16,14))): add(s,f,0,v=v)
if __name__=='__main__':
    import sys,traceback
    k,n=int(os.environ.get('K','0')),int(os.environ.get('N','1')); names=sys.argv[1:] or [x for x in ALL if not os.path.exists(f'/tmp/icons/{x}.png')]
    for q in names[k::n]:
        t=time.time()
        try: reset(int(os.environ.get('SZ','256')),int(os.environ.get('SP','32'))); f,(az,el)=ALL[q]; f(M()); shoot(f'/tmp/icons/{q}.png',az,el,0.94); print('ICON',q,round(time.time()-t,1),flush=True)
        except Exception: print('FALHA',q,traceback.format_exc()[-300:],flush=True)
    print('ACABOU',flush=True)
