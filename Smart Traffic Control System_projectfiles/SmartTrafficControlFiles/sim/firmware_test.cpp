// Test runner only. This interprets the actual HEX instruction words, not a
// second traffic algorithm. Nothing from this file runs on the FPGA.
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;
static void require(bool ok,const string& why){if(!ok)throw runtime_error(why);}
static void require(bool ok,const char* why){if(!ok)throw runtime_error(why);}
struct Machine {
 array<uint16_t,32768> ram{};
 array<uint16_t,16> r{},ui{},back_ui{};
 array<uint16_t,72> cars{},back_cars{};
 map<string,unsigned> sym;
 deque<unsigned> keys;
 unsigned pc=0,flags=0,frame=0,display=0,word_count=0;
 uint64_t cycles=0,instructions=0,worst_cycles=0,step_start=0;
 bool pending=false,fast=true;
 unsigned commit_pc=0,poll_pc=0,main_pc=0,last_address=0;
 static constexpr uint64_t PERIOD=840000;
 Machine(){
  ifstream f("firmware/traffic.hex");unsigned w;size_t n=0;
  while(f>>hex>>w){require(n<ram.size(),"HEX too long");ram[n++]=w;}
  require(n==32768,"missing/full HEX image required");
  ifstream s("firmware/symbols.txt");string name;
  while(s>>name>>hex>>w)sym[name]=w;
  require(sym.count("main_poll"),"missing symbols");
  commit_pc=sym.at("wait_commit");poll_pc=sym.at("poll_frame");main_pc=sym.at("main_poll");last_address=sym.at("FRAME_LAST");
 }
 unsigned v(const string& name)const{return ram[sym.at(name)];}
 int p(unsigned i,unsigned field)const{return int16_t(ram[0x6100+16*i+field]);}
 void tick(){frame=(frame+1)&65535;if(pending){cars=back_cars;ui=back_ui;pending=false;display++;}}
 void advance(unsigned n){uint64_t end=cycles+n;while(cycles/PERIOD<end/PERIOD){cycles=(cycles/PERIOD+1)*PERIOD;tick();}cycles=end;}
 uint16_t load(unsigned a){
  if((a>>8)!=255)return ram[a&32767];
  switch(a){case 0xFF00:return frame;case 0xFF01:return !keys.empty();
   case 0xFF02:{if(keys.empty())return 0;auto c=keys.front();keys.pop_front();return c;}
   case 0xFF20:return pending;case 0xFF21:return display;default:return 0;}
 }
 void store(unsigned a,uint16_t val){
  if((a>>8)!=255){
   require((a>=0x6000&&a<0x6380)||a==0x6F00||(a>=0x7F00&&a<0x7F40),"invalid firmware RAM write");
   ram[a&32767]=val;return;
  }
  require(!pending,"write while back buffer locked");
  if(a>=0xFF10&&a<=0xFF1F)back_ui[a-0xFF10]=val;
  else if(a>=0xFF40&&a<0xFF88)back_cars[a-0xFF40]=val;
  else if(a==0xFF20&&val==1){
   pending=true;worst_cycles=max(worst_cycles,cycles-step_start);
  }else require(false,"invalid peripheral write");
 }
 bool condition(unsigned c){bool z=flags&1,n=flags&4,l=flags&8;
  switch(c){case 0:return z;case 1:return !z;case 2:return flags&16;case 3:return !(flags&16);
   case 4:return l;case 5:return !l;case 6:return n;case 7:return !n;case 8:return flags&2;
   case 9:return !(flags&2);case 10:return !l&&!z;case 11:return l||z;
   case 12:return !n&&!z;case 13:return n||z;case 14:return true;default:return false;}
 }
 void step(){
  if(fast&&((pc==commit_pc&&pending)||
     (pc==poll_pc&&keys.empty()&&ram[last_address]==frame))){
   cycles=(cycles/PERIOD+1)*PERIOD;tick();step_start=cycles;return;
  }
  require(pc<0x3000,"PC escaped program");
  unsigned op=ram[pc],major=op>>12,d=(op>>8)&15,s=op&15,sub=(op>>4)&15;
  pc=(pc+1)&32767;instructions++;
  uint16_t a=r[d],b=r[s],out=0;unsigned clocks=4;bool write=false;
  auto arithmetic=[&](bool subtract,uint16_t rhs,bool compare){
   out=subtract?uint16_t(a-rhs):uint16_t(a+rhs);
   if(compare){flags=(flags&18)|(a==rhs?1:0)|(int16_t(a)<int16_t(rhs)?4:0)|(a<rhs?8:0);}
   else {bool carry=subtract?a<rhs:(unsigned(a)+rhs)>65535;
    bool overflow=subtract?(((a^rhs)&(a^out)&32768)!=0):(((~(a^rhs))&(a^out)&32768)!=0);
    flags=(flags&13)|(carry?16:0)|(overflow?2:0);}
  };
  switch(major){
   case 0:
    switch(sub){
     case 0:break;case 1:out=a&b;write=true;break;case 2:out=a|b;write=true;break;
     case 3:out=a^b;write=true;break;case 5:arithmetic(false,b,false);write=true;break;
     case 6:out=a+b;write=true;break;case 9:arithmetic(true,b,false);write=true;break;
     case 11:arithmetic(true,b,true);break;case 13:out=b;write=true;break;
     case 14:out=uint16_t(unsigned(a)*b);write=true;break;default:require(false,"unsupported register opcode");}
    break;
   case 1:out=a&(op&255);write=true;break;
   case 2:out=a|(op&255);write=true;break;
   case 3:out=a^(op&255);write=true;break;
   case 4:
    if(sub==0){out=load(b);write=true;clocks=5;}
    else if(sub==4)store(b,a);
    else if(sub==12){if(condition(d))pc=b&32767;}
    else {require(false,"unsupported special opcode");}
    break;
   case 5:arithmetic(false,uint16_t(int16_t(int8_t(op&255))),false);write=true;break;
   case 6:out=a+int8_t(op&255);write=true;break;
   case 8:{int count=op&31;if(count&16)count-=32;
    if(count>=0)out=uint16_t(unsigned(a)<<count);
    else out=(op&32)?uint16_t(int16_t(a)>>-count):uint16_t(a>>-count);
    write=true;break;}
   case 9:arithmetic(true,uint16_t(int16_t(int8_t(op&255))),false);write=true;break;
   case 11:arithmetic(true,uint16_t(int16_t(int8_t(op&255))),true);break;
   case 12:if(condition(d))pc=(pc+int8_t(op&255))&32767;break;
   case 13:out=op&255;write=true;break;
   case 14:out=uint16_t(unsigned(a)*uint16_t(int16_t(int8_t(op&255))));write=true;break;
   case 15:out=(op&255)<<8;write=true;break;
   default:require(false,"unsupported opcode");
  }
  if(write)r[d]=out;
  advance(clocks);
  if(pc==main_pc&&!pending)step_start=cycles;
  require(r[13]>=0x7F00&&r[13]<0x7F40,"stack outside reserved area");
 }
 void next(initializer_list<unsigned> commands={}){
  for(auto c:commands){require(keys.size()<16,"key queue full");keys.push_back(c);}
  unsigned target=display+1;uint64_t start=instructions;
  while(display<target){step();if(instructions-start>=1500000)throw runtime_error("CPU did not commit a frame; pc="+to_string(pc)+" phase="+to_string(v("PHASE"))+" r0="+to_string(r[0])+" r1="+to_string(r[1])+" r10="+to_string(r[10])+" r11="+to_string(r[11])+" sp="+to_string(r[13]));}
 }
};
static uint64_t checked_frames=0;
static void safety(const Machine& m){
 require(!(m.v("NS")==2&&m.v("EW")==2),"conflicting main greens");
 require(m.v("PHASE")<=9,"invalid phase");
 struct Body{double e,n,te,tn,len,width;unsigned slot;};vector<Body> bodies;
 for(unsigned i=0;i<24;i++)if(m.p(i,0)){
  require(m.cars[i*3]<=1023&&m.cars[i*3+1]<=1023,"sprite bounds");
  require(m.p(i,8)>=0&&m.p(i,8)<=103,"velocity range");
  int route=(i%4)*3+m.p(i,5),progress=m.p(i,7);
  int end=((m.ram[0x5505+6*m.p(i,5)]+63)/64)*64;
  int base=clamp(progress,0,end),index=base>>6;
  require(index<255,"route index out of range");
  int at=0x3000+3*(route*256+index),e0=int16_t(m.ram[at]),n0=int16_t(m.ram[at+1]);
  int e1=int16_t(m.ram[at+3]),n1=int16_t(m.ram[at+4]);
  double te=e1-e0,tn=n1-n0,len=hypot(te,tn);
  if(base==end || len==0){int art=m.ram[at+2];te=art==3?1:art==1?-1:0;tn=art==2?1:art==0?-1:0;len=1;}
  unsigned type=m.p(i,6)>>3;const double lengths[]={4.8,6.6,8,5.2,8.5};
  require(type<=4,"invalid service sprite identity");
  Body a{(e0+((e1-e0)*(base&63)>>6))/16.0+te/len*(progress-base)/64.0,
    (n0+((n1-n0)*(base&63)>>6))/16.0+tn/len*(progress-base)/64.0,
    te/len,tn/len,lengths[type],type?2.6:2.2,i};
  for(auto b:bodies){double dx=a.e-b.e,dy=a.n-b.n;if(dx*dx+dy*dy>400)continue;
   bool separated=false;for(auto axis:array<array<double,2>,4>{{{a.te,a.tn},{-a.tn,a.te},{b.te,b.tn},{-b.tn,b.te}}}){
    double x=axis[0],y=axis[1];double ra=a.len*abs(x*a.te+y*a.tn)+a.width*abs(-x*a.tn+y*a.te);
    double rb=b.len*abs(x*b.te+y*b.tn)+b.width*abs(-x*b.tn+y*b.te);
    if(abs(dx*x+dy*y)>=ra+rb-0.001)separated=true;
   }require(separated,"car body overlap, phase "+to_string(m.v("PHASE"))+" slot "+to_string(i)+" peer "+to_string(b.slot)+" progress "+to_string(progress)+" / "+to_string(m.p(b.slot,7)));
  }bodies.push_back(a);
 }
 if(m.v("PHASE")==8){
  require(m.v("WALK_BUSY")==0,"conflicting traffic during WALK");
  int progress=m.v("PED_PROGRESS"),dx=(progress*57)>>6,dy=dx>>1,sx=0,sy=0;
  switch(m.v("REQ_DIR")){case 0:sx=375-dx;sy=283-dy;break;case 1:sx=411+dx;sy=209+dy;break;
   case 2:sx=411+dx;sy=283-dy;break;case 3:sx=375-dx;sy=209+dy;break;}
  double pe=((sx+3-396)-2*(sy+12-256))/4.0,pn=(-(sx+3-396)-2*(sy+12-256))/4.0;
  for(auto b:bodies)require(!(abs((pe-b.e)*b.te+(pn-b.n)*b.tn)<b.len+1.5&&abs(-(pe-b.e)*b.tn+(pn-b.n)*b.te)<b.width+1.5),"pedestrian/car overlap");
 }
 // Independently compare the lamp indicators with the route conflict table.
 const unsigned bits[4]={8,2,4,1};
 unsigned permissive=0,go=m.v("LEFT_MASK");
 for(unsigned d=0;d<4;d++){
  bool allowed=m.v(d<2?"NS":"EW")==2;
  if(m.v("HAVE_REQUEST")&&m.v("REQ_PED")&&(m.v("PHASE")==2||m.v("PHASE")==8))
   allowed=allowed&&!(m.ram[0x5530+d*3]&(1<<m.v("REQ_DIR")));
  if(allowed)permissive|=bits[d];
 }
 if(!m.v("FAULT")&&m.v("EVENT_STAGE")==2&&m.v("BUS_PICKUP")!=2&&m.v("BUS_PICKUP")!=3&&
    (!m.p(m.v("EVENT_SLOT"),1)||(m.v("EVENT_TYPE")!=4&&m.p(m.v("EVENT_SLOT"),7)>=9600)))permissive=bits[m.v("EVENT_DIR")];
 for(unsigned i=0;i<24;i++)if(m.p(i,0)&&m.p(i,5)==0&&m.p(i,1)&&m.p(i,2)&&m.p(i,7)<m.ram[0x5504])
  go|=(permissive&bits[i%4]);
 require(m.ui[13]==((go<<4)|permissive),"left arrow display disagrees with turn permission");
 if(m.v("BUS_PICKUP")==2){
  require(m.v("NS")==0&&m.v("EW")==0&&m.ui[13]==0,"school bus stops every signal");
  require((m.ui[6]>>14)==2,"boarding flag missing");
  require(m.ui[14]==((180-m.v("BUS_TICKS"))*45>>7),"boarding progress");
  for(unsigned i=0;i<24;i++)if(m.p(i,0))require(m.p(i,8)==0,"car moving during pickup");
 }
 checked_frames++;
}
static uint64_t worst=0;
static void run_frame(Machine& m,initializer_list<unsigned> keys={}){
 array<int,24> entered{},live{},old_type{};array<unsigned,24> old_x{};
 for(unsigned i=0;i<24;i++){entered[i]=m.p(i,1);live[i]=m.p(i,0);old_x[i]=m.cars[i*3];old_type[i]=m.p(i,6)>>3;}
 array<int,24> positions{};for(unsigned i=0;i<24;i++)positions[i]=m.p(i,7);
 bool boarding=m.v("BUS_PICKUP")==2;
 m.next(keys);safety(m);worst=max(worst,m.worst_cycles);
 for(unsigned i=0;i<24;i++){
  if(live[i]&&!m.p(i,0)&&m.v("RUNNING"))
   require(old_x[i]+28<154 || old_x[i]>=668,"car disappeared while visible");
  if(!live[i]&&m.p(i,0)&&i>=20)
   require(m.p(i,7)<0&&(m.cars[i*3]+28<154||m.cars[i*3]>=668),"service spawned on screen");
  if(i<20)require((m.cars[i*3+2]>>5)==0,"ordinary car transformed into service");
  if(i>=20&&live[i]&&m.p(i,0))require(old_type[i]==(m.cars[i*3+2]>>5),"service changed identity in mid-trip");
 }
 if(boarding&&m.v("BUS_PICKUP")==2)
  for(unsigned i=0;i<24;i++)require(m.p(i,7)==positions[i],"position changed while child boards");
 if(m.v("FAULT")||m.v("EVENT_STAGE")){
  require(m.v("NS")==0&&m.v("EW")==0,"priority must hold the ordinary axes red");
  for(unsigned i=0;i<24;i++)if(!entered[i]&&m.p(i,1)){
   require(!m.v("FAULT")&&m.v("EVENT_STAGE")==2&&
          (m.v("EVENT_SLOT")==i || (i<20&&i%4==m.v("EVENT_DIR")&&m.v("BUS_PICKUP")!=2&&m.v("BUS_PICKUP")!=3)),
           "conflicting traffic entered during priority/fault");
   unsigned t=m.v("EVENT_SLOT");
   if(i<20&&t<24){
    if(entered[t])
     require(m.v("EVENT_TYPE")!=4&&positions[t]>=9600,"follower entered before service rear cleared");
    else
     require(m.p(i,7)-int(m.ram[0x5500+6*m.p(i,5)])>positions[t]-4352,
             "normal car entered ahead of its emergency priority");
   }
  }
 }
}
static void generated_files(){
 Machine m;m.keys.push_back(1);m.fast=false;
 ofstream trace("sim/build/trace.txt");
 for(unsigned n=0;n<20000;n++){m.step();trace<<hex<<m.pc<<' '<<m.flags;for(auto v:m.r)trace<<' '<<v;trace<<'\n';}
 Machine g;ofstream golden("sim/build/frames.hex");
 for(unsigned f=1;f<=32;f++){
  if(f==1)g.next({1});else if(f==5)g.next({4,9});else if(f==10)g.next({2});else if(f==13)g.next({1});else if(f==25)g.next({3});else if(f==28)g.next({1});else g.next();
  for(auto v:g.ui)golden<<hex<<setw(4)<<setfill('0')<<v<<'\n';
  for(auto v:g.cars)golden<<hex<<setw(4)<<setfill('0')<<v<<'\n';
 }
 cout<<"PASS: generated instruction trace and 32 CPU/display golden frames\n";
 vector<pair<Machine,unsigned>> checkpoints;
 for(unsigned d=0;d<4;d++)for(unsigned movement=0;movement<3;movement++){
  Machine c;c.next({1,4+d,8+movement});bool found=false;
  for(unsigned n=0;n<2400;n++){
   Machine before=c;c.next();unsigned t=c.v("TARGET");
   if(t<20&&c.p(t,1)){
    if(movement==0&&c.p(t,2)&&before.p(t,2)==0){checkpoints.emplace_back(before,0);found=true;break;}
    int entry=c.ram[0x5500+movement*6];
    if(movement!=0&&c.p(t,7)>entry+400){checkpoints.emplace_back(c,0);found=true;break;}
   }
  }
  require(found,"missing late-turn RTL checkpoint");
 }
 for(unsigned d=0;d<4;d++){
  Machine c;c.next({1,11,4+d});bool found=false;
  for(unsigned n=0;n<1000;n++){c.next();if(c.v("PHASE")==8&&c.v("TIMER")==150){checkpoints.emplace_back(c,0);found=true;break;}}
  require(found,"missing mid-crossing RTL checkpoint");
 }
 {Machine c;c.next({1,4,8});for(unsigned n=0;n<450;n++)c.next();c.next({12});for(unsigned n=0;n<100;n++)c.next();checkpoints.emplace_back(c,16);}
 {Machine c;c.next({1,11,7});for(unsigned n=0;n<1000;n++){c.next();if(c.v("PHASE")==8&&c.v("TIMER")==150)break;}require(c.v("PHASE")==8,"pause fixture must be walking");checkpoints.emplace_back(c,2);}
 for(unsigned type=1;type<=4;type++){
  Machine c;c.next({1,11+type,3+type});
  for(unsigned n=0;n<1800;n++){c.next();if(c.v("EVENT_STAGE")==2)break;}
  require(c.v("EVENT_STAGE")==2,"missing priority RTL checkpoint");checkpoints.emplace_back(c,0);
 }
 {Machine c;c.next({1});for(unsigned n=0;n<420;n++)c.next();checkpoints.emplace_back(c,0);}
 {Machine c;c.next({1,12,4});for(unsigned n=0;n<1200;n++){c.next();if(c.v("EVENT_STAGE")==2)break;}checkpoints.emplace_back(c,17);}
 for(unsigned d=0;d<4;d++){
  Machine c;c.next({1,15,4+d});
  for(unsigned n=0;n<2000;n++){c.next();if(c.v("BUS_PICKUP")==2&&c.v("BUS_TICKS")==90)break;}
  require(c.v("BUS_PICKUP")==2,"school bus RTL boarding checkpoint");checkpoints.emplace_back(c,0);
 }
 for(unsigned type=1;type<=4;type++){
  Machine c;c.next({1,11+type,3+type});
  for(unsigned n=0;n<2400;n++){
   c.next();unsigned slot=c.v("EVENT_SLOT");
   if(slot<24&&c.p(slot,1)&&c.p(slot,7)>=6000)break;
  }
  unsigned slot=c.v("EVENT_SLOT");
  require(slot<24&&c.p(slot,1)&&c.p(slot,8)>0,"rolling RTL checkpoint");
  checkpoints.emplace_back(c,0);
 }
 require(checkpoints.size()==32,"checkpoint count");
 ofstream out("sim/build/checkpoints.hex");
 auto word=[&](unsigned v){out<<hex<<setw(4)<<setfill('0')<<v<<'\n';};
 word(checkpoints.size());
 for(auto& pair:checkpoints){
  Machine g=pair.first;word(pair.second);
  for(unsigned a=0x6000;a<0x6380;a++)word(g.ram[a]);
  g.r.fill(0);g.r[13]=0x7F00;g.pc=g.main_pc;g.flags=0;g.frame=0;g.display=0;g.cycles=0;g.instructions=0;
  g.pending=false;g.ram[g.last_address]=65535;g.keys.clear();g.ui.fill(0);g.cars.fill(0);g.back_ui.fill(0);g.back_cars.fill(0);g.step_start=0;
  if(pair.second)g.keys.push_back(pair.second);
  for(unsigned f=0;f<2;f++){g.next();for(auto v:g.ui)word(v);for(auto v:g.cars)word(v);}
 }
 cout<<"PASS: generated 32 late-state RTL checkpoints, including rolling service crossings and far-side boarding\n";
}
int main(int argc,char** argv){try{
 cout.setf(ios::unitbuf);
 if(argc>1&&string(argv[1])=="--fixtures-only"){generated_files();return 0;}
 for(unsigned dir=0;dir<4;dir++)for(unsigned turn=0;turn<3;turn++){
  Machine m;run_frame(m,{1,4+dir,8+turn});bool center=false,turned=false,finished=false;
  for(unsigned f=0;f<2400;f++){
   run_frame(m);unsigned t=m.v("TARGET");
   if(t<20){if(m.p(t,1)&&!m.p(t,2)&&m.p(t,5)==0&&m.p(t,8)<4)center=true;if(m.p(t,2)&&m.p(t,5)==int(turn))turned=true;}
   if(f>300&&m.v("PHASE")==1){finished=true;break;}
  }
  require(finished&&turned&&(turn!=0||center),"direction/turn did not finish "+to_string(dir)+"/"+to_string(turn));
  cout<<"PASS: CPU direction "<<dir<<" movement "<<turn<<"; center yield and completion\n";
 }
 for(unsigned d=0;d<4;d++){
  Machine m;run_frame(m,{1,11,4+d});unsigned walking=0,parallel=0;
  for(unsigned f=0;f<1150;f++){run_frame(m);if(m.v("PHASE")==8){walking++;if(m.v("OCCUPIED"))parallel++;require(m.v(d<2?"NS":"EW")==2,"parallel axis not green");}}
  require(walking==300&&parallel>10,"WALK duration/parallel traffic");cout<<"PASS: CPU pedestrian "<<d<<" with compatible moving traffic\n";
 }
 {Machine m;run_frame(m,{1});for(unsigned f=0;f<3600;f++)run_frame(m);
  run_frame(m,{2});auto cars=m.cars;auto timer=m.v("TIMER");for(unsigned f=0;f<120;f++)run_frame(m);
  require(cars==m.cars&&timer==m.v("TIMER"),"pause did not freeze");run_frame(m,{1});for(unsigned f=0;f<120;f++)run_frame(m);
  run_frame(m,{3});require(m.v("RUNNING")==0&&m.v("PHASE")==0,"soft reset");for(unsigned i=0;i<24;i++)require(!(m.cars[i*3+2]&16),"reset left visible car");
  run_frame(m,{1});require(m.v("RUNNING")==1,"restart");cout<<"PASS: 60 seconds default, pause/resume, reset/restart\n";
 }
 {Machine m;run_frame(m,{1,4,8});for(unsigned f=0;f<450;f++)run_frame(m);
  run_frame(m,{12});for(unsigned f=0;f<450;f++)run_frame(m);
  require(m.v("NS")==0&&m.v("EW")==0,"emergency admission");run_frame(m,{16});for(unsigned f=0;f<1700;f++)run_frame(m);
  require(!m.v("EVENT_STAGE")&&!m.v("HAVE_REQUEST"),"emergency recovery phase="+to_string(m.v("PHASE"))+" stage="+to_string(m.v("EVENT_STAGE"))+" target="+to_string(m.v("TARGET"))+" slot="+to_string(m.v("EVENT_SLOT")));cout<<"PASS: staged left turn through emergency hold/release\n";
 }
 {Machine m;run_frame(m,{1,4,8,5,6,10});bool served=false;
  for(unsigned f=0;f<3800;f++){run_frame(m);if(m.v("HAVE_REQUEST")&&m.v("REQ_DIR")==2&&m.v("REQ_MOVE")==2)served=true;}
  require(served&&!m.v("HAVE_REQUEST")&&!m.v("EVENT_STAGE"),"queued latest request");cout<<"PASS: latest queued direction and movement\n";
 }
 for(unsigned d=0;d<4;d++){
  Machine m;run_frame(m,{1});for(unsigned f=0;f<900;f++)run_frame(m);
  run_frame(m,{4+d,8+d%3});bool finished=false;
  for(unsigned f=0;f<2800;f++){run_frame(m);if(f>300&&m.v("PHASE")==1){finished=true;break;}}
  require(finished,"request during established default traffic");
 }
 cout<<"PASS: all directions requested after established default traffic\n";
 // New cases: each service must actually enter, leave, and restore the
 // normal phase without deleting ordinary traffic or giving two greens.
 for(unsigned type=1;type<=4;type++)for(unsigned d=0;d<4;d++){
  Machine m;run_frame(m,{1});for(unsigned n=0;n<240;n++)run_frame(m);
  run_frame(m,{11+type,4+d});bool passed=false,finished=false,shared_stream=false,other_queue=false;unsigned boarding_frames=0;
  for(unsigned n=0;n<2400;n++){
   run_frame(m);
   if(m.v("EVENT_STAGE")==2){
    require(m.v("EVENT_TYPE")==type&&m.v("EVENT_DIR")==d,"priority selection");
    unsigned t=m.v("EVENT_SLOT");require(t==20+d,"priority slot direction");
    require(m.v("NS")==0&&m.v("EW")==0,"normal axis green during priority");
    require((m.ui[6]&7)==type && ((m.ui[6]>>7)&31)==t,"priority graphics packet");
    if(m.p(t,1))passed=true;
    if(m.p(t,0)&&m.p(t,7)>=4352&&m.p(t,7)<9600)
     require(m.p(t,8)>0,"service vehicle paused inside intersection");
    if(type<=3&&m.p(t,0)&&m.cars[t*3]>=126&&m.cars[t*3]<668)
     require(m.p(t,8)>0,"emergency stopped while visible");
    if(type<=3&&m.p(t,0)&&m.cars[t*3]>=126&&m.cars[t*3]<668){
     bool ahead=false,behind=false;
     int service_rel=m.p(t,7)-4352;
     for(unsigned i=0;i<20;i++)if(m.p(i,0)&&m.cars[i*3]>=137&&m.cars[i*3]<657){
      if(i%4==d){
       int rel=m.p(i,7)-int(m.ram[0x5500+6*m.p(i,5)]);
       if(rel>service_rel&&m.p(i,8)>0)ahead=true;
       if(rel<service_rel&&m.p(i,8)>0)behind=true;
      }else if(!m.p(i,1))other_queue=true;
     }
     if(ahead&&behind)shared_stream=true;
    }
    if(m.v("BUS_PICKUP")==2){boarding_frames++;
     require(m.p(t,1)&&m.p(t,7)==int(m.v("BUS_STOP"))&&m.v("BUS_STOP")>=10368,
             "bus must board on exit side after rear clears");}
   }
   if(passed&&m.v("EVENT_STAGE")==0){finished=true;break;}
  }
  require(passed&&finished,"priority service failed to pass and restore "+to_string(type)+"/"+to_string(d));
  if(type==4)require(boarding_frames==180,"school bus did not stop for exactly 180 frames");
  else require(shared_stream&&other_queue,"missing moving lead/follower or cross-traffic queue "+to_string(type)+"/"+to_string(d));
 }
 cout<<"PASS: all 16 service vehicle/direction combinations enter, exit and auto-restore\n";
 cout<<"PASS: emergency vehicles never stop while visible in all 12 type/direction cases\n";
 cout<<"PASS: every emergency travels with visible moving cars ahead and behind, and other approaches remain populated\n";
 cout<<"PASS: all four school bus directions cross before holding every vehicle for 180 boarding frames\n";
 // Request service after the normal queues have been running for a while.
 for(unsigned d=0;d<4;d++){
  Machine m;run_frame(m,{1});for(unsigned n=0;n<900;n++)run_frame(m);
  run_frame(m,{12+d%3,4+d});bool visible=false,passed=false;
  for(unsigned n=0;n<3000;n++){
   run_frame(m);unsigned slot=m.v("EVENT_SLOT");
   if(slot<24&&m.p(slot,0)){
    if(m.cars[slot*3]>=126&&m.cars[slot*3]<668){visible=true;require(m.p(slot,8)>0,"queued emergency stopped on screen");}
    if(m.p(slot,1))passed=true;
   }
   if(passed&&!m.v("EVENT_STAGE"))break;
  }
  require(visible&&passed&&!m.v("EVENT_STAGE"),"established queue release failed");
 }
 cout<<"PASS: four established-traffic requests clear the approach before continuous emergency arrival\n";
 {Machine m;run_frame(m,{1});unsigned axes=0,changes=0,last=2;
  for(unsigned n=0;n<3600;n++){run_frame(m);if(m.v("PHASE")==1){unsigned axis=m.v("IDLE_AXIS");axes|=1<<axis;if(last!=2&&axis!=last)changes++;last=axis;}}
  require(axes==3&&changes>=3,"idle axis alternation");cout<<"PASS: repeated EW/NS idle alternation with safe clearance\n";
 }
 {Machine m;run_frame(m,{1,15,7,11,4,12,6,17});
  for(unsigned n=0;n<200;n++){run_frame(m);require(m.v("FAULT")&&m.v("NS")==0&&m.v("EW")==0&&m.v("EVENT_STAGE")!=2,"fault priority");}
  run_frame(m,{17});bool emergency=false,bus=false,ped=false;
  for(unsigned n=0;n<4500;n++){
   run_frame(m);
   if(m.v("EVENT_STAGE")==2&&m.v("EVENT_TYPE")==1)emergency=true;
   if(m.v("PHASE")==8){require(emergency&&!bus,"pedestrian before emergency or after bus");ped=true;}
   if(m.v("EVENT_STAGE")==2&&m.v("EVENT_TYPE")==4){require(emergency&&ped,"bus before higher priority");bus=true;}
   if(bus&&m.v("EVENT_STAGE")==0)break;
  }
  require(emergency&&ped&&bus,"priority order did not complete");cout<<"PASS: fault > emergency > pedestrian > bus > normal\n";
 }
 {Machine m;run_frame(m,{1,11,7});for(unsigned n=0;n<1200;n++){run_frame(m);if(m.v("PHASE")==8&&m.v("TIMER")==150)break;}
  require(m.v("PHASE")==8,"WALK fixture");run_frame(m,{12,4,17});
  require(m.v("PHASE")==8&&m.v("WALK_MASK")&&m.v("FAULT"),"fault interrupted active walker");
  for(unsigned n=0;n<160;n++)run_frame(m);
  require(m.v("PHASE")!=8&&m.v("EVENT_STAGE")==1,"fault did not wait for walker");
  run_frame(m,{17});bool passed=false;
  for(unsigned n=0;n<2200;n++){run_frame(m);if(m.v("EVENT_STAGE")==2)passed=true;if(passed&&!m.v("EVENT_STAGE"))break;}
  require(passed&&!m.v("EVENT_STAGE"),"emergency did not recover after WALK fault");
  cout<<"PASS: active WALK finishes during fault, emergency resumes after release\n";
 }
 {Machine m;run_frame(m,{1,15,4});
  for(unsigned n=0;n<1200;n++){run_frame(m);if(m.v("EVENT_STAGE")==2)break;}
  require(m.v("EVENT_TYPE")==4&&m.v("EVENT_STAGE")==2,"bus fixture");
  run_frame(m,{13,5});bool fire=false,bus=false;
  for(unsigned n=0;n<3500;n++){run_frame(m);
   if(m.v("EVENT_STAGE")==2&&m.v("EVENT_TYPE")==2)fire=true;
   if(fire&&m.v("EVENT_STAGE")==2&&m.v("EVENT_TYPE")==4)bus=true;
   if(bus&&!m.v("EVENT_STAGE"))break;
  }
  require(fire&&bus&&!m.v("EVENT_STAGE"),"emergency failed to preempt and requeue bus");
  cout<<"PASS: firetruck preempts not-yet-admitted bus, then bus is served\n";
 }
 {Machine m;run_frame(m,{1,15,4});
  for(unsigned n=0;n<2400;n++){run_frame(m);unsigned slot=m.v("EVENT_SLOT");if(slot<24&&m.p(slot,1)&&m.p(slot,7)<9600)break;}
  require(m.v("EVENT_TYPE")==4&&m.p(m.v("EVENT_SLOT"),1),"bus crossing fixture");
  run_frame(m,{12,6});bool boarded=false,emergency=false;
  for(unsigned n=0;n<3200;n++){
   run_frame(m);if(m.v("EVENT_TYPE")==4&&m.v("BUS_PICKUP")==2)boarded=true;
   if(m.v("EVENT_TYPE")==1&&m.v("EVENT_STAGE")==2){require(boarded,"crossing bus was abandoned before pickup");emergency=true;}
   if(emergency&&!m.v("EVENT_STAGE"))break;
  }
  require(boarded&&emergency&&!m.v("EVENT_STAGE"),"post-entry school bus priority recovery");
  cout<<"PASS: bus already crossing completes far-side boarding before queued ambulance\n";
 }
 {Machine m;run_frame(m,{1,15,4});
  for(unsigned n=0;n<2000;n++){run_frame(m);if(m.v("BUS_PICKUP")==2)break;}
  require(m.v("BUS_PICKUP")==2,"boarding priority fixture");
  run_frame(m,{2});unsigned paused=m.v("BUS_TICKS");
  for(unsigned n=0;n<30;n++)run_frame(m);
  require(m.v("BUS_TICKS")==paused,"pickup timer advanced while paused");
  run_frame(m,{1,12,6,17});
  for(unsigned n=0;n<200;n++)run_frame(m);
  require(m.v("FAULT")&&m.v("BUS_PICKUP")==0&&m.v("BUS_BOARDED")==1,"child must finish while fault keeps traffic red");
  require(m.v("EVENT_TYPE")==4&&m.v("EVENT_PENDING")==1,"emergency request lost during pickup");
  run_frame(m,{17});bool emergency=false;
  for(unsigned n=0;n<2600;n++){run_frame(m);if(m.v("EVENT_TYPE")==1&&m.v("EVENT_STAGE")==2)emergency=true;if(emergency&&!m.v("EVENT_STAGE"))break;}
  require(emergency&&!m.v("EVENT_STAGE"),"emergency did not run after completed pickup");
  cout<<"PASS: pause, fault and queued emergency during school bus boarding\n";
 }
 {Machine m;run_frame(m,{1});uint32_t random=0x571011;
  for(unsigned f=0;f<10000;f++){
   random^=random<<13;random^=random>>17;random^=random<<5;
   if(f%700==500)run_frame(m,{12+(random%4)});
   else if(f%700==560)run_frame(m,{16});
   else if(f%31==0){unsigned d=(random>>8)%4;if(random&1)run_frame(m,{4+d,8+(random%3)});else run_frame(m,{11,4+d});}
   else run_frame(m);
  }
  cout<<"PASS: 10000 seeded mixed-input frames with turn/WALK requests and emergency holds\n";
 }
 require(worst<840000,"CPU misses native video-frame deadline");
 cout<<"PASS: "<<checked_frames<<" checked firmware frames; peak CPU work "<<worst<<" / 840000 clocks\n";
 generated_files();return 0;
}catch(const exception& e){cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
