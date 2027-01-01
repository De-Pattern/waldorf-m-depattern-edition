"""Where the busiest functions of the DSP should lie, so that they do not push each other out of the instruction cache. Writes cache_places.txt.
Run it on a build without that file, after larger changes of the DSP code: python3 cache_places.py"""
import sys,pickle,subprocess,os,re
sys.argv=['x'];TE='/home/claude/m/te'
exec(open('t_flashreads.py').read().split("W=[")[0])
R={}
def measure(s,f):
    T=[]
    def blk(u,a,sz,x):
        if a>=0x08000000:T.append((a-0x08000000)|(sz<<20))
    h=s.u.hook_add(UC_HOOK_BLOCK,blk);s.u.ctl_flush_tb();f();T.clear();f();s.u.hook_del(h);s.u.ctl_flush_tb();R['t']=np.array(T,dtype=np.uint32);return 0,0,0
for n,w in enumerate((('new',1,0,20,6,1),('new',1,0,18,7,1),('new',0,0,15,6,1),('new',0,0,20,1,1),('new',2,0,0,6,1),('new',1,None,15,2,0,0),('new',1,None,0,0,0,0),('new',0,None,0,3,0,0),('new',2,None,0,0,0,0))):
    run(*w);R['t'].tofile(f'/tmp/cache_trace{n}.bin');print(n,w,len(R['t']),flush=True)

MAP=TE+'/build/dsp/patch.map'
UNITS="import re,sys\nL=open(sys.argv[1]).read().splitlines();U=[];i=0\non=False\nfor k,l in enumerate(L):\n    if l.startswith('.tail'):on=True\n    if l.startswith('.itcm'):on=False\n    if not on:continue\n    m=re.match(r' (\\.text\\S*)\\s*(.*)$',l)\n    if m:\n        r=m[2] or L[k+1].strip();q=re.match(r'(0x[0-9a-f]+)\\s+(0x[0-9a-f]+)\\s+(\\S+)',r)\n        if q and int(q[2],16) and int(q[1],16)>=0x080a0000:U.append((m[1],int(q[1],16)-0x08000000,int(q[2],16),q[3].split('/')[-1]))\nopen('units.txt','w').write(''.join(f'{a} {s} {n}|{o}\\n' for n,a,s,o in U));print(len(U),sum(u[2] for u in U))\n"
OPT=r'''#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#define MU 600
static int ua[MU],us[MU],nu,off[MU],hot[MU];static char nm[MU][200];
static uint32_t *T[16];static int nT[16],nt;static short *own[16];static double W[16];static int base[MU];
static int run(int k,int *bu){static int w0[256],w1[256];memset(w0,-1,sizeof w0);memset(w1,-1,sizeof w1);int c=0;
 for(int i=0;i<nT[k];i++){uint32_t t=T[k][i],a=t&0xfffff,z=t>>20;int o=own[k][i];if(o>=0)a=base[o]+(a-ua[o]);
  for(int l=a>>5,e=(a+z-1)>>5;l<=e;l++){int s=l&255;if(w0[s]==l)continue;if(w1[s]==l){w1[s]=w0[s];w0[s]=l;continue;}w1[s]=w0[s];w0[s]=l;c++;if(bu)bu[o<0?MU-1:o]++;}}
 return c;}
static double cost(){double s=0;for(int k=0;k<nt;k++)s+=W[k]*run(k,0);return s;}
int main(int c,char**v){FILE*f=fopen("units.txt","r");while(fscanf(f,"%d %d %199s",&ua[nu],&us[nu],nm[nu])==3)nu++;
 nt=atoi(v[1]);for(int k=0;k<nt;k++){char p[64];sprintf(p,"/tmp/cache_trace%d.bin",k);FILE*g=fopen(p,"rb");fseek(g,0,2);nT[k]=ftell(g)/4;rewind(g);T[k]=malloc(4*nT[k]);fread(T[k],4,nT[k],g);own[k]=malloc(2*nT[k]);W[k]=1;
  for(int i=0;i<nT[k];i++){int a=T[k][i]&0xfffff;own[k][i]=-1;for(int u=0;u<nu;u++)if(a>=ua[u]&&a<ua[u]+us[u]){own[k][i]=u;hot[u]++;break;}}}
 for(int u=0;u<nu;u++)base[u]=ua[u];
 printf("now");for(int k=0;k<nt;k++)printf(" %d",run(k,0));puts("");
 /* virtual addresses: every unit in its own 32 KB so that only its place in the way counts */
 for(int u=0;u<nu;u++)base[u]=0x200000+u*0x10000+(ua[u]&0x1fff);
 double best=cost();int ord[MU],n=0;for(int u=0;u<nu;u++)if(hot[u]>50)ord[n++]=u;
 for(int i=0;i<n;i++)for(int j=i+1;j<n;j++)if(hot[ord[j]]*1.0*1>hot[ord[i]]){int t=ord[i];ord[i]=ord[j];ord[j]=t;}
 for(int pass=0;pass<6;pass++){double was=best;for(int i=0;i<n;i++){int u=ord[i],bo=base[u];for(int s=0;s<256;s++){int old=base[u];base[u]=0x200000+u*0x10000+s*32;double x=cost();if(x<best){best=x;bo=base[u];}base[u]=old;}base[u]=bo;}
  printf("pass %d: %.0f |",pass,best);for(int k=0;k<nt;k++)printf(" %d",run(k,0));puts("");fflush(stdout);if(was-best<best*.002)break;}
 f=fopen("places.txt","w");for(int i=0;i<n;i++)fprintf(f,"%d %d %s\n",(base[ord[i]]&0x1fff),us[ord[i]],nm[ord[i]]);fclose(f);
 static int bu[MU];for(int k=0;k<1;k++)run(k,bu);int st=bu[MU-1];printf("stock part of trace 0 misses %d, hot units %d\n",st,n);return 0;}
'''
os.makedirs('/tmp/cache_places',exist_ok=True);os.chdir('/tmp/cache_places')
open('units.py','w').write(UNITS);open('opt.c','w').write(OPT)
subprocess.run([sys.executable,'units.py',MAP],check=True);subprocess.run(['gcc','-O3','-w','-o','opt','opt.c'],check=True);subprocess.run(['./opt','9'],check=True)
text="# Where the busiest functions lie in a way of the instruction cache (8 KiB). Made by tests/emulation/cache_places.py from what runs in\n# nine kinds of sound; make_patch.py puts them there. It only makes the DSP faster: without this file all works as well.\n"
for l in open('places.txt'):
    off,_,n=l.split();n,ob=n.rsplit('|',1);text+=f'{off} */{ob}({n})\n'
open(TE+'/src/dsp/cache_places.txt','w').write(text)
