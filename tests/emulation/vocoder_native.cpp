#include "vocoder.h"
#include <cstdio>
#include <vector>
#include <cstdlib>
int main(int c,char**v){auto rd=[](const char*n){std::vector<float>x;FILE*f=fopen(n,"rb");float t;while(fread(&t,4,1,f)==1)x.push_back(t);fclose(f);return x;};auto x=rd(v[1]),k=rd(v[2]);FILE*f=fopen(v[3],"wb");
 static vocoder::State s;vocoder::clear(s);float out[2][16];vocoder::Settings to{(float)atof(v[4]),(float)atof(v[5]),(float)atof(v[6]),(float)atof(v[9]),(float)(atof(v[7])/127),(float)atof(v[8])};
 for(size_t b=0;b<x.size()/16;b++){vocoder::Keys q;for(int n=0;n<6;n++){q.step[n]=k[13*b+n];q.level[n]=k[13*b+6+n];}vocoder::run(s,&x[16*b],out,to,q);for(int n=0;n<16;n++){fwrite(&out[0][n],4,1,f);fwrite(&out[1][n],4,1,f);}}}
