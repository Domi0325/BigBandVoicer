#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../JazzAttack.h"
#include "../Performance.h"
#include <cassert>
#include <iostream>
#include <cmath>
int main(){
    using namespace bbv;
    VelocityContext c;
    assert(sizeof(Performance::presets)/sizeof(Performance::presets[0])==23);
    assert(saxProfiles[0].measured && !saxProfiles[1].measured && !saxProfiles[3].measured);
    for(int i=0;i<6;++i) assert(std::abs(velocityForRise(altoRise[i],saxProfiles[0])-measuredVelocity[i])<.001f);
    for(int v=1;v<=127;++v){
       assert(adaptiveVelocity(v,1,0,false,0,1,true,c,0)==v);
       assert(adaptiveVelocity(v,0,0,false,1,1,true,c,0)==v);
       assert(adaptiveVelocity(v,1,5,false,1,1,true,c,0)==v);
       assert(adaptiveVelocity(v,3,0,false,1,1,true,c,0)<=adaptiveVelocity(v,21,0,false,1,1,true,c,0));
    }
    for(int i=0;i<6;++i)c.observe(50,i*1000);
    assert(c.median()==50);
    assert(c.compress(120)<90);
    assert(c.compress(60)==60);
    assert(adaptiveVelocity(120,1,0,false,1,1,true,c,0)<adaptiveVelocity(120,1,0,false,1,1,false,c,0));
    c.expire(1000000,48000);
    assert(c.count==0);
    for(int p=0;p<23;++p)for(int v=1;v<=127;++v)for(int i=0;i<4;++i)
      for(bool solo:{false,true})for(float trim:{.5f,1.f,1.5f})for(float r:{-1.f,0.f,1.f}){
        int x=adaptiveVelocity(v,p,i,solo,1,trim,true,c,r);
        assert(x>=1 && x<=127);
      }
    std::cout<<"JazzAttack tests passed\n";
    for(int v:{20,40,60,80,100,127})std::cout<<v<<" -> Ballad "<<adaptiveVelocity(v,3,0,false,1,1,false,c,0)<<" / Fast "<<adaptiveVelocity(v,21,0,false,1,1,false,c,0)<<"\n";
}
