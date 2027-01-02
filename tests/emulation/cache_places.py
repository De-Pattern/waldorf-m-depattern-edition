"""Where the code of the DSP should lie so that the processor seldom waits for the flash: which functions run from the ITCM RAM (src/dsp/itcm.txt), and
the places of the others in the instruction cache (cache_places.txt). Records what runs in twelve kinds of sound and searches. Run it after larger
changes of the DSP code, then build again: python3 cache_places.py. t_cache.py tells what it gives."""
import sys,os,re,json,subprocess
HERE=os.getcwd();TREE='/home/claude/m/te';WORK='/tmp/cache_places';os.makedirs(WORK,exist_ok=True)
L=json.load(open(TREE+'/src/dsp/patch_layout.json'))
# a branch in the flash does not reach the ITCM RAM; and what runs before it is loaded cannot be there
NEAR={s['hook'] for s in L['sites'] if s['kind'] in('call','jump') and not s.get('far') and not s.get('keep')}|{'memcpy','memset','_Z15moved_code_initv'}
sys.argv=['x'];exec(open('/home/claude/m/re/t_cache.py').read().split("W=[")[0])
import numpy as np
def measure(s,f):
    global R
    T=[]
    def blk(u,a,sz,x):T.append(a if a<0x08000000 else a-0x08000000+0x10000);T.append(sz)
    h=s.u.hook_add(UC_HOOK_BLOCK,blk);s.u.ctl_flush_tb();f();T.clear();f();s.u.hook_del(h);s.u.ctl_flush_tb();R=np.array(T,dtype=np.uint32);return 0,0,0
WL=[('new',1,0,20,6,0,0),('new',1,0,18,7,1,1),('new',1,0,15,6,0,1),('new',1,0,5,1,0,0),('new',1,0,None,6,0,0),('new',0,0,15,6,0,1),('new',0,0,20,7,0,0),('new',2,0,None,6,0,1),('new',1,None,15,2,0,0),('new',1,0,None,0,0,0),('new',0,0,None,3,0,0),('new',2,0,None,0,0,0)]
os.chdir(WORK)
if 1:
    H=os.getcwd();
    for n,w in enumerate(WL):os.chdir(HERE);run(*w);os.chdir(H);R.tofile(f't{n}.bin');print(n,w,len(R)//2,flush=True)
L=open(TREE+'/build/dsp/patch.map').read().splitlines();U=[];on=False
for k,l in enumerate(L):
    if re.match(r'\.(tail|itcm)',l):on=True
    elif re.match(r'\.\w',l):on=False
    if not on:continue
    m=re.match(r' (\.\S*text\S*)\s*(.*)$',l)
    if m:
        r=m[2] or L[k+1].strip();q=re.match(r'(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+(\S+)',r)
        if q and int(q[2],16):
            a=int(q[1],16);a=a if a<0x4000 else a-0x08000000+0x10000
            U.append((a,int(q[2],16),m[1]+'|'+q[3].split('/')[-1],1))
near=set(NEAR)
def fixed(n):
    f=n.split('|')[0].replace('.text.','')
    return 2 if f in('veneer_0800838c','veneer_08008ea4','veneer_0800972a') else 0 if f.startswith('veneer_') or f in near or '__stub' in n or f=='.text' or '.a(' in n or n.endswith(')') else 1
open('units.txt','w').write(''.join('%d %d %s %d %d\n'%(u[0],u[1],u[2],u[3],fixed(u[2])) for u in U if '__stub' not in u[2] or u[0]>=0x4000))
OPT=r'''#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#define MU 700
static int can[MU],ua[MU],us[MU],mv[MU],nu,hot[MU],in[MU],base[MU];static char nm[MU][260];
static uint32_t *T[16];static int nT[16],nt;static short *own[16];static double W[16];static int LIM=6430;
static int run(int k,int *bu){static int w0[256],w1[256];memset(w0,-1,sizeof w0);memset(w1,-1,sizeof w1);int c=0;
 for(int i=0;i<nT[k];i++){uint32_t a=T[k][2*i],z=T[k][2*i+1];int o=own[k][i];if(o<0&&a<0x10000)continue;if(o>=0){if(in[o])continue;a=base[o]+(a-ua[o]);}
  for(int l=a>>5,e=(a+z-1)>>5;l<=e;l++){int s=l&255;if(w0[s]==l)continue;if(w1[s]==l){w1[s]=w0[s];w0[s]=l;continue;}w1[s]=w0[s];w0[s]=l;c++;if(bu)bu[o<0?MU-1:o]++;}}
 return c;}
static double cost(){double s=0;for(int k=0;k<nt;k++)s+=W[k]*run(k,0);return s;}
static void show(const char*t){printf("%s",t);for(int k=0;k<nt;k++)printf(" %d",run(k,0));int z=0;for(int u=0;u<nu;u++)if(in[u])z+=us[u];printf(" | itcm %d\n",z);fflush(stdout);}
static int used(){int z=0;for(int u=0;u<nu;u++)if(in[u])z+=us[u]+12;return z;}
static void place(int passes){int ord[MU],n=0;for(int u=0;u<nu;u++)if(mv[u]&&!in[u]&&hot[u]>40)ord[n++]=u;
 for(int i=0;i<n;i++)for(int j=i+1;j<n;j++)if(hot[ord[j]]>hot[ord[i]]){int t=ord[i];ord[i]=ord[j];ord[j]=t;}
 double best=cost();for(int p=0;p<passes;p++){for(int i=0;i<n;i++){int u=ord[i],bo=base[u];for(int s=0;s<256;s+=(p?1:4)){base[u]=0x200000+u*0x10000+s*32;double x=cost();if(x<best){best=x;bo=base[u];}}base[u]=bo;}show("placed");}}
int main(int c,char**v){FILE*f=fopen("units.txt","r");while(fscanf(f,"%d %d %259s %d %d",&ua[nu],&us[nu],nm[nu],&mv[nu],&can[nu])==5)nu++;
 nt=12;for(int k=0;k<nt;k++){char p[64];sprintf(p,"t%d.bin",k);FILE*g=fopen(p,"rb");fseek(g,0,2);nT[k]=ftell(g)/8;rewind(g);T[k]=malloc(8*nT[k]);fread(T[k],8,nT[k],g);own[k]=malloc(2*nT[k]);W[k]=k==0||k==1||k==2||k==5||k==6?2:1;
  for(int i=0;i<nT[k];i++){int a=T[k][2*i];own[k][i]=-1;for(int u=0;u<nu;u++)if(a>=ua[u]&&a<ua[u]+us[u]){own[k][i]=u;hot[u]++;break;}}}
 for(int u=0;u<nu;u++){base[u]=ua[u];in[u]=ua[u]<0x4000;}
 show("now");
 for(int u=0;u<nu;u++)if(mv[u]){base[u]=0x200000+u*0x10000+((ua[u]*7)&0x1fe0);in[u]=can[u]==2;}
 show("all in flash");place(1);
 for(int round=0;round<3;round++){
  for(;;){double b=cost(),bg=0;int bu=-1;int z=used();for(int u=0;u<nu;u++)if(!in[u]&&hot[u]>40&&can[u]==1&&z+us[u]+12<=LIM){in[u]=1;double g=(b-cost())/(us[u]+12);in[u]=0;if(g>bg){bg=g;bu=u;}}if(bu<0||bg*(us[bu])<30)break;in[bu]=1;if(round==2)printf(" + %s %d %.2f\n",nm[bu],us[bu],bg);}
  show("filled");place(round==2?2:1);
  /* throw out what gives least, and fill again */
  if(round<2)for(int q=0;q<6;q++){double b=cost(),lw=1e9;int bu=-1;for(int u=0;u<nu;u++)if(in[u]&&can[u]!=2){in[u]=0;double g=(cost()-b)/us[u];in[u]=1;if(g<lw){lw=g;bu=u;}}if(bu>=0)in[bu]=0;}
 }
 show("end");for(int u=0;u<nu;u++)if(in[u])printf("ITCM %s %d\n",nm[u],us[u]);
 int bu[MU];memset(bu,0,sizeof bu);for(int k=0;k<nt;k++)run(k,bu);for(int q=0;q<25;q++){int m=0;for(int u=0;u<MU;u++)if(bu[u]>bu[m])m=u;printf("still misses %d %s %d\n",bu[m],m==MU-1?"other":nm[m],m==MU-1?0:us[m]);bu[m]=0;}
 f=fopen("places.txt","w");for(int u=0;u<nu;u++)if(mv[u]&&!in[u]&&hot[u]>40)fprintf(f,"%d %s\n",base[u]&0x1fff,nm[u]);fclose(f);return 0;}
'''
open('opt.c','w').write(OPT);subprocess.run(['gcc','-O3','-march=native','-w','-o','opt','opt.c'],check=True)
o=subprocess.run(['./opt'],check=True,capture_output=True,text=True).stdout;print(o)

sec=lambda n:'*/%s(%s)'%(n.split('|')[1],n.split('|')[0])
open(TREE+'/src/dsp/itcm.txt','w').write('# What runs from the ITCM RAM beside the code of 1.11 that moved_code.cpp puts there. Made by tests/emulation/cache_places.py from what\n# runs in twelve kinds of sound: what would miss the instruction cache most for its size.\n'+''.join(sec(n)+'\n' for n in re.findall(r'(?m)^ITCM (\S+) \d+',o)))
open(TREE+'/src/dsp/cache_places.txt','w').write('# Where the busiest functions lie in a way of the instruction cache (8 KiB). Made by tests/emulation/cache_places.py from what runs in\n# twelve kinds of sound; make_patch.py puts them there. It only makes the DSP faster: without this file all works as well.\n'+''.join('%s %s\n'%(l.split()[0],sec(l.split()[1])) for l in open('places.txt') if 'stub' not in l))
