// Fumes untuk D4 Horizon RC132 - port dari Fumes 1.0.4 (c) 2026 defthrets, lisensi MIT.
#include "d4.hpp"
#include "d4_touch.hpp"
#include "stations.h"
#include <stdio.h>
#include <math.h>
#include <initializer_list>
using namespace d4;

#define NATIVES(X) X(PLAYER_ID) X(PLAYER_PED_ID) X(IS_PED_IN_ANY_VEHICLE) X(GET_VEHICLE_PED_IS_IN) X(GET_PED_IN_VEHICLE_SEAT) \
 X(DOES_ENTITY_EXIST) X(GET_ENTITY_MODEL) X(GET_ENTITY_SPEED) X(GET_ENTITY_COORDS) X(IS_ENTITY_AT_COORD) \
 X(GET_VEHICLE_CLASS) X(GET_VEHICLE_NUMBER_PLATE_TEXT) X(SET_VEHICLE_ENGINE_ON) X(GET_IS_VEHICLE_ENGINE_RUNNING) \
 X(GET_HASH_KEY) X(STAT_GET_INT) X(STAT_SET_INT) X(ADD_BLIP_FOR_COORD) X(DOES_BLIP_EXIST) X(SET_BLIP_SPRITE) \
 X(SET_BLIP_SCALE) X(SET_BLIP_AS_SHORT_RANGE) X(SET_BLIP_ROUTE) X(DRAW_RECT) X(DRAW_LINE) X(SET_TEXT_SCALE) \
 X(SET_TEXT_OUTLINE) X(BEGIN_TEXT_COMMAND_DISPLAY_TEXT) X(ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME) \
 X(END_TEXT_COMMAND_DISPLAY_TEXT) X(GET_CLOSEST_OBJECT_OF_TYPE) X(GET_ENTITY_BONE_INDEX_BY_NAME) \
 X(GET_WORLD_POSITION_OF_ENTITY_BONE) X(GET_PED_BONE_INDEX) X(REQUEST_MODEL) X(HAS_MODEL_LOADED) \
 X(CREATE_OBJECT) X(ATTACH_ENTITY_TO_ENTITY) X(DELETE_ENTITY) X(SET_ENTITY_AS_MISSION_ENTITY) \
 X(GET_VEHICLE_PETROL_TANK_HEALTH) X(PLAY_SOUND_FRONTEND) X(IS_PED_SHOOTING) X(ADD_EXPLOSION) X(ADD_PETROL_DECAL) X(GET_SELECTED_PED_WEAPON) \
 X(GET_MISSION_FLAG) X(REQUEST_NAMED_PTFX_ASSET) X(HAS_NAMED_PTFX_ASSET_LOADED) X(USE_PARTICLE_FX_ASSET) \
 X(START_PARTICLE_FX_NON_LOOPED_ON_ENTITY)

struct V3{float x,y,z;};
static float dist(V3 a,V3 b){float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;return sqrtf(x*x+y*y+z*z);}
static uint32_t F(float f){return bits(f);}
static uint32_t H(const char* s){return uint32_t(call<GET_HASH_KEY>(s));}

// Hasil vektor: 3 slot di api->result. Diverifikasi saat jalan (vecOk).
static bool vecCall(uint64_t h,int n,const uint64_t* a,V3& v){
  uint64_t r; if(!api->result||!invokeHash(h,n,a,r))return false;
  v={real(uint32_t(api->result[0])),real(uint32_t(api->result[1])),real(uint32_t(api->result[2]))};
  return isfinite(v.x)&&isfinite(v.y)&&isfinite(v.z)&&fabsf(v.x)<20000&&fabsf(v.y)<20000;
}
static bool coords(int e,V3& v){uint64_t a[]={uint64_t(e),1};return vecCall(GET_ENTITY_COORDS,2,a,v);}
static bool boneAt(int e,const char* name,V3& v){
  int b=int(call<GET_ENTITY_BONE_INDEX_BY_NAME>(e,name)); if(b<0)return false;
  uint64_t a[]={uint64_t(e),uint64_t(b)};return vecCall(GET_WORLD_POSITION_OF_ENTITY_BONE,2,a,v);
}
static bool near(int e,float x,float y,float z,float r){return call<IS_ENTITY_AT_COORD>(e,F(x),F(y),F(z),F(r),F(r),F(8),0,1,0)&1;}

// ---------- pengaturan (tersimpan) ----------
static int cfgLang=0,cfgMult=0,cfgPrice=1,cfgGrade=0,cfgHose=1,cfgHazard=1,cfgX=133,cfgY=810,cfgH=206;
static const float MULT[]={1,2,4,8,15,30}, PRICE[]={.75f,1.55f,3,6};
static const float GPRICE[]={1,1.12f,1.25f}, GECO[]={1,.96f,.90f};
static const char* GNAME[]={"Regular","Plus","Premium"};
static const char* L(const char* id,const char* en){return cfgLang?en:id;}
static void path(char* out,const char* n){snprintf(out,600,"%s/%s",api->directory?api->directory:".",n);}

// ---------- tangki ----------
static float can=20;static int cfgLeak=1,canMode=0; // canMode: 0 tuang, 1 sedot
struct Tank{uint32_t key;float litres;uint32_t used;};
static Tank tanks[256];static int ntank=0;static bool dirty=false;static uint32_t clockUse=0;
static void save(){
  char p[600],t[600];path(t,"fumes2.tmp");path(p,"fumes2.txt");
  FILE* f=fopen(t,"w");if(!f)return;
  fprintf(f,"%d %d %d %d %d %d %d %d %d\n",cfgLang,cfgMult,cfgPrice,cfgGrade,cfgHose,cfgHazard,cfgX,cfgY,cfgH);
  for(int i=0;i<ntank;++i)fprintf(f,"%u %.3f\n",tanks[i].key,tanks[i].litres);
  fprintf(f,"can %.3f %d\n",can,cfgLeak);
  if(fclose(f)==0&&rename(t,p)==0)dirty=false;
}
static int clampi(int v,int a,int b){return v<a?a:v>b?b:v;}
static void load(){
  char p[600];path(p,"fumes2.txt");FILE* f=fopen(p,"r");if(!f)return;
  if(fscanf(f,"%d %d %d %d %d %d %d %d %d",&cfgLang,&cfgMult,&cfgPrice,&cfgGrade,&cfgHose,&cfgHazard,&cfgX,&cfgY,&cfgH)==9){
    unsigned k;float l;
    while(ntank<256&&fscanf(f,"%u %f",&k,&l)==2)if(isfinite(l)&&l>=0&&l<=1000)tanks[ntank++]={k,l,0};
    float c;int lk;if(fscanf(f," can %f %d",&c,&lk)==2&&isfinite(c)&&c>=0&&c<=20){can=c;cfgLeak=lk&1;}
  }
  cfgLang&=1;cfgMult=clampi(cfgMult,0,5);cfgPrice=clampi(cfgPrice,0,3);cfgGrade=clampi(cfgGrade,0,2);
  cfgX=clampi(cfgX,5,980);cfgY=clampi(cfgY,100,900);cfgH=clampi(cfgH,80,400);fclose(f);
}

// indeks = kelas kendaraan 0..22; angka konsumsi L/100km dari Fumes.ini
static const float PER100[23]={7.5f,9,13.5f,10.5f,16.5f,14,13,20,4.5f,16,30,22,13,0,28,60,45,20,14,35,32,0,22};
static const float SIZE[23]={45,60,75,55,70,60,64,80,16,90,200,100,80,0,200,0,0,150,90,250,300,0,100};
static uint32_t electric[24],diesel[2],petrol[6];static int nElectric=0;
static bool isDiesel(int car){
  uint32_t m=uint32_t(call<GET_ENTITY_MODEL>(car));int c=int(call<GET_VEHICLE_CLASS>(car));
  for(uint32_t h:petrol)if(h==m)return false;
  for(uint32_t h:diesel)if(h==m)return true;
  return c==20||c==10||c==11||c==17||c==19;
}
static Tank* tankOf(int car){
  if(!car||!(call<DOES_ENTITY_EXIST>(car)&1))return nullptr;
  int c=int(call<GET_VEHICLE_CLASS>(car));if(c<0||c>22||SIZE[c]<=0)return nullptr;
  uint32_t m=uint32_t(call<GET_ENTITY_MODEL>(car));
  for(int i=0;i<nElectric;++i)if(electric[i]==m)return nullptr;
  uint32_t k=2166136261u^m;const char* s=(const char*)call<GET_VEHICLE_NUMBER_PLATE_TEXT>(car);
  for(int i=0;s&&s[i]&&i<16;++i)k=(k^uint8_t(s[i]))*16777619u;
  for(int i=0;i<ntank;++i)if(tanks[i].key==k){tanks[i].used=++clockUse;if(tanks[i].litres>SIZE[c])tanks[i].litres=SIZE[c];return &tanks[i];}
  int at=ntank<256?ntank++:0;
  if(ntank>=256)for(int i=1;i<256;++i)if(tanks[i].used<tanks[at].used)at=i;
  float r=((k*2654435761u)>>8&1023)/1023.f;
  bool mission=call<GET_MISSION_FLAG>()&1;
  tanks[at]={k,SIZE[c]*(mission?1.f:.18f+r*.67f),++clockUse};dirty=true;return &tanks[at];
}

// ---------- gambar ----------
static void rect(float x,float y,float w,float h,int r,int g,int b,int a){call<DRAW_RECT>(F(x),F(y),F(w),F(h),r,g,b,a,0);}
static void text(const char* s,float x,float y,float scale){
  call<SET_TEXT_SCALE>(F(scale),F(scale));call<SET_TEXT_OUTLINE>();
  call<BEGIN_TEXT_COMMAND_DISPLAY_TEXT>("STRING");call<ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME>(s);
  call<END_TEXT_COMMAND_DISPLAY_TEXT>(F(x),F(y),0);
}
static char note[96];static uint32_t noteUntil=0,now=0;
static void say(const char* s){snprintf(note,sizeof note,"%s",s);noteUntil=now+3500;}
static void gauge(int car,const Tank& t){
  float cap=SIZE[int(call<GET_VEHICLE_CLASS>(car))],fr=t.litres/cap;fr=fr<0?0:fr>1?1:fr;
  float x=cfgX/1000.f,y=cfgY/1000.f,h=cfgH/1000.f,w=.0065f;
  rect(x,y,w+.003f,h+.006f,0,0,0,160);
  bool low=fr<=.12f; int r=low?220:235,g=low?50:170,b=low?40:40;
  rect(x,y+h*(1-fr)/2,w,h*fr,r,g,b,184);
  char s[32];snprintf(s,sizeof s,"%.0f L",t.litres);text(s,x-.008f,y+h/2+.006f,.26f);
}

// ---------- uang ----------
static float owed=0;
static int* cashBuf(){static int v;return &v;}
static uint32_t cashStat(){
  uint32_t m=uint32_t(call<GET_ENTITY_MODEL>(ped()));
  if(m==H("player_zero"))return H("SP0_TOTAL_CASH");
  if(m==H("player_one"))return H("SP1_TOTAL_CASH");
  if(m==H("player_two"))return H("SP2_TOTAL_CASH");
  return 0;
}
static bool readCash(uint32_t st,int& v){*cashBuf()=0;bool ok=st&&(call<STAT_GET_INT>(st,cashBuf(),-1)&1);v=*cashBuf();return ok;}
static void settle(){
  int n=int(owed),money;uint32_t st=cashStat();
  if(n>0&&readCash(st,money)){call<STAT_SET_INT>(st,money>n?money-n:0,1);owed-=n;}
}

// ---------- pengisian ----------
static float sessionL=0,sessionCost=0;
// kembalikan false bila penuh / uang habis
static bool pour(Tank& t,int car,float litres,float station){
  float cap=SIZE[int(call<GET_VEHICLE_CLASS>(car))];
  if(t.litres>=cap-.01f){say(L("Tangki penuh","Tank full"));return false;}
  if(litres>cap-t.litres)litres=cap-t.litres;
  float unit=0;
  if(station>0){
    bool d=isDiesel(car);unit=PRICE[cfgPrice]*station*(d?1.06f:GPRICE[cfgGrade]);
    int money;if(readCash(cashStat(),money)&&money<owed+litres*unit){say(L("Uang tidak cukup","Not enough money"));return false;}
  }
  t.litres+=litres;owed+=litres*unit;sessionL+=litres;sessionCost+=litres*unit;dirty=true;
  return true;
}

// ---------- nozzle & selang ----------
static bool carrying=false;static V3 pumpPos;static float pumpPrice=1;static int nozzle=0;
static const char* PUMPS[]={"prop_gas_pump_1a","prop_gas_pump_1b","prop_gas_pump_1c","prop_gas_pump_1d",
  "prop_gas_pump_old2","prop_gas_pump_old3","prop_vintage_pump"};
static float stationPrice(V3 p){
  float best=1,d=80;for(int i=0;i<NSTATION;++i){float q=dist(p,{STATIONS[i].x,STATIONS[i].y,STATIONS[i].z});if(q<d){d=q;best=STATIONS[i].price;}}return best;
}
static bool findPump(V3 me,V3& out){
  static uint32_t next=0;static bool found=false;static V3 last;
  if(int32_t(now-next)>=0){next=now+300;found=false;float best=2.4f;
    for(const char* n:PUMPS){
      int o=int(call<GET_CLOSEST_OBJECT_OF_TYPE>(F(me.x),F(me.y),F(me.z),F(4.f),H(n),0,0,0));V3 p;
      if(o&&coords(o,p)&&dist(me,{p.x,p.y,me.z})<best){best=dist(me,{p.x,p.y,me.z});last=p;found=true;}
    }}
  out=last;return found&&dist(me,{last.x,last.y,me.z})<2.4f;
}
static bool filler(int car,V3& v){
  for(const char* n:{"petrolcap","petroltank_l","petroltank","petroltank_r","wheel_lr"})if(boneAt(car,n,v))return true;
  return coords(car,v);
}
static void dropNozzle(){
  if(nozzle&&(call<DOES_ENTITY_EXIST>(nozzle)&1)){static int h;h=nozzle;call<SET_ENTITY_AS_MISSION_ENTITY>(h,1,1);call<DELETE_ENTITY>(&h);}
  nozzle=0;carrying=false;
}
static void takeNozzle(V3 pump){
  carrying=true;pumpPos=pump;pumpPrice=stationPrice(pump);sessionL=sessionCost=0;
  say(L("Nozzle diambil. Tahan ISI di dekat tutup tangki","Nozzle taken. Hold ISI at the fuel door"));
}
static void updateNozzle(int me){
  static uint32_t model=0;if(!model)model=H("prop_cs_fuel_nozle");
  call<REQUEST_MODEL>(model);
  if(!nozzle&&(call<HAS_MODEL_LOADED>(model)&1)){
    V3 p;if(!coords(me,p))return;
    nozzle=int(call<CREATE_OBJECT>(model,F(p.x),F(p.y),F(p.z+1),0,0,0));
    if(nozzle)call<ATTACH_ENTITY_TO_ENTITY>(nozzle,me,int(call<GET_PED_BONE_INDEX>(me,57005)),
      F(.055f),F(.02f),F(0),F(0),F(270),F(-90),1,1,0,0,2,1);
  }
}
static void hose(int me){
  V3 end;bool ok=nozzle&&coords(nozzle,end);
  if(!ok){if(!coords(me,end))return;}
  V3 a={pumpPos.x,pumpPos.y,pumpPos.z+1.35f},prev=a;
  for(int i=1;i<=16;++i){
    float t=i/16.f,sag=sinf(t*3.14159f)*.55f;
    V3 p={a.x+(end.x-a.x)*t,a.y+(end.y-a.y)*t,a.z+(end.z-a.z)*t-sag};
    for(int k=-1;k<=1;++k){float o=k*.012f;
      call<DRAW_LINE>(F(prev.x+o),F(prev.y),F(prev.z+o),F(p.x+o),F(p.y),F(p.z+o),15,15,15,255);}
    prev=p;
  }
}

static bool vecOk=false;
// ---------- tumpahan, mobil ditinggal, tangki bocor ----------
static void puddle(V3 p){
  static uint32_t next=0;if(int32_t(now-next)<0)return;next=now+250;
  call<ADD_PETROL_DECAL>(F(p.x),F(p.y),F(p.z),F(.3f),F(.5f),F(.6f));
}
struct Used{int car;uint32_t key;};static Used used[8];static int nextUsed=0;
static void remember(int car,uint32_t key){
  for(Used&u:used)if(u.car==car){u.key=key;return;}
  for(Used&u:used)if(!u.car){u={car,key};return;}
  used[nextUsed++%8]={car,key};
}
// mobil yang pernah dikemudikan: tetap minum kalau menyala, dan bocor kalau tangkinya tertembak
static void others(int driven,float dt){
  for(Used&u:used){
    if(!u.car)continue;
    Tank* t=tankOf(u.car);
    if(!t||t->key!=u.key){u.car=0;continue;}
    bool running=call<GET_IS_VEHICLE_ENGINE_RUNNING>(u.car)&1;
    if(u.car!=driven&&running&&t->litres>0){
      t->litres-=1.4f*dt/3600.f*MULT[cfgMult]*(isDiesel(u.car)?.82f:GECO[cfgGrade]);dirty=true;
    }
    if(cfgLeak&&t->litres>0){
      float hp=real(uint32_t(call<GET_VEHICLE_PETROL_TANK_HEALTH>(u.car)));
      if(hp>-4000&&hp<700){
        t->litres-=.4f*dt;dirty=true;V3 q;
        if(vecOk&&coords(u.car,q)){q.z-=.5f;puddle(q);}
      }
    }
    if(t->litres<=0){t->litres=0;if(running)call<SET_VEHICLE_ENGINE_ON>(u.car,0,1,1);}
  }
}

// ---------- menu ----------
static bool menuOpen=false;static int row=0;
static void change(){
  switch(row){
    case 0:cfgLang^=1;break; case 1:cfgGrade=(cfgGrade+1)%3;break; case 2:cfgMult=(cfgMult+1)%6;break;
    case 3:cfgPrice=(cfgPrice+1)%4;break; case 4:cfgHose^=1;break; case 5:cfgHazard^=1;break;
    case 6:cfgX=cfgX>=970?10:cfgX+10;break; case 7:cfgY=cfgY>=900?100:cfgY+20;break; case 8:cfgH=cfgH>=320?100:cfgH+20;break;
    case 9:canMode^=1;break; case 10:cfgLeak^=1;break;
  }
  dirty=true;
}
static void drawMenu(){
  rect(.5f,.46f,.34f,.66f,0,0,0,200);text("FUMES",.35f,.14f,.5f);
  char v[12][64];
  snprintf(v[0],64,"%s: %s",L("Bahasa","Language"),cfgLang?"English":"Indonesia");
  snprintf(v[1],64,"%s: %s",L("Jenis bensin","Fuel grade"),GNAME[cfgGrade]);
  snprintf(v[2],64,"%s: x%.0f",L("Boros","Consumption"),MULT[cfgMult]);
  snprintf(v[3],64,"%s: $%.2f/L",L("Harga","Price"),PRICE[cfgPrice]);
  snprintf(v[4],64,"%s: %s",L("Selang","Hose"),cfgHose?"ON":"OFF");
  snprintf(v[5],64,"%s: %s",L("Bahaya tembakan","Forecourt hazard"),cfgHazard?"ON":"OFF");
  snprintf(v[6],64,"%s X: %d",L("Meteran","Gauge"),cfgX);
  snprintf(v[7],64,"%s Y: %d",L("Meteran","Gauge"),cfgY);
  snprintf(v[8],64,"%s: %d",L("Tinggi meteran","Gauge height"),cfgH);
  snprintf(v[9],64,"%s: %s (%.1f L)",L("Jeriken","Jerry can"),canMode?L("SEDOT","SIPHON"):L("TUANG","POUR"),can);
  snprintf(v[10],64,"%s: %s",L("Tangki bocor","Tank leaks"),cfgLeak?"ON":"OFF");
  snprintf(v[11],64,"%s",L("Tutup menu","Close menu"));
  text(L("MENU = pindah, ISI = ubah","MENU = next, ISI = change"),.35f,.72f,.30f);
  for(int i=0;i<12;++i){if(i==row)rect(.5f,.237f+i*.04f,.32f,.036f,235,170,40,120);text(v[i],.35f,.22f+i*.04f,.34f);}
}

// ---------- logika utama ----------
static int lastCar=0,blips[NSTATION];
static void blipsUpdate(int me,bool low){
  static uint32_t next=0;static int routed=-1;if(int32_t(now-next)<0)return;next=now+5000;
  int best=-1;float bd=1e9f;V3 p;bool have=vecOk&&coords(me,p);
  for(int i=0;i<NSTATION;++i){const Station&s=STATIONS[i];
    if(!blips[i]||!(call<DOES_BLIP_EXIST>(blips[i])&1)){
      blips[i]=int(call<ADD_BLIP_FOR_COORD>(F(s.x),F(s.y),F(s.z)));
      call<SET_BLIP_SPRITE>(blips[i],361);call<SET_BLIP_SCALE>(blips[i],F(.75f));call<SET_BLIP_AS_SHORT_RANGE>(blips[i],1);}
    if(have&&dist(p,{s.x,s.y,s.z})<bd){bd=dist(p,{s.x,s.y,s.z});best=i;}
  }
  int want=low?best:-1;
  if(want!=routed){if(routed>=0)call<SET_BLIP_ROUTE>(blips[routed],0);if(want>=0)call<SET_BLIP_ROUTE>(blips[want],1);routed=want;}
}

static bool init(){
  if(!touchApi||(engine!=1611&&engine!=1730))return false;
  const char* e[]={"voltic","voltic2","surge","dilettante","dilettante2","khamelion","caddy","caddy2","caddy3","airtug",
    "raiden","cyclone","tezeract","neon","imorgon","iwagen","omnisegt","virtue","powersurge"};
  // caddy/airtug bermesin bensin di mod asli (PetrolModels), jadi dilewati di daftar listrik
  nElectric=0;for(int i=0;i<19;++i)if(i<6||i>9)electric[nElectric++]=H(e[i]);
  diesel[0]=H("firetruk");diesel[1]=H("ambulance");
  const char* pt[]={"taxi","caddy","caddy2","caddy3","airtug","mower"};for(int i=0;i<6;++i)petrol[i]=H(pt[i]);
  load();return true;
}

static void tick(uint32_t ms){
  static uint32_t prev=0,lastSave=0,chime=0,bang=0;static bool held=false,tapped=false,wasLow=false;
  float dt=prev?(ms-prev)/1000.f:0;prev=ms;now=ms;if(dt>.25f)dt=.25f;
  TouchEvent e{};tapped=false;
  for(int i=0;i<64&&pollTouch(e);++i){
    if(e.action==TouchCancelAll){held=false;continue;}
    if(e.id==1&&!menuOpen){
      if(e.action==TouchDown){held=true;tapped=true;}
      if(e.action==TouchUp||e.action==TouchCancel)held=false;
    } else if(e.action==TouchUp){
      if(e.id==2){if(!menuOpen){menuOpen=true;row=0;held=false;}else row=(row+1)%12;}
      else if(menuOpen&&e.id==1){if(row==11){menuOpen=false;row=0;save();}else change();}
    }
  }
  int me=ped();if(!me){held=false;return;}
  int car=(call<IS_PED_IN_ANY_VEHICLE>(me,0)&1)?int(call<GET_VEHICLE_PED_IS_IN>(me,0)):0;
  bool driver=car&&int(call<GET_PED_IN_VEHICLE_SEAT>(car,-1,0))==me;
  if(car)lastCar=car;

  // verifikasi sekali: baca posisi lalu cocokkan dengan game
  if(!vecOk){V3 p;if(coords(me,p)&&(p.x!=0||p.y!=0)&&near(me,p.x,p.y,p.z,2))vecOk=true;}

  Tank* t=tankOf(car?car:lastCar);
  if(driver&&t)remember(car,t->key);
  others(driver?car:0,dt);
  bool low=false;
  if(driver&&t){
    int c=int(call<GET_VEHICLE_CLASS>(car));float cap=SIZE[c];
    float v=real(uint32_t(call<GET_ENTITY_SPEED>(car)));if(!(v>=0&&v<200))v=0;
    bool running=call<GET_IS_VEHICLE_ENGINE_RUNNING>(car)&1;
    if(running){
      float per=PER100[c],use=v*dt/100000.f*per;
      if(c==8)use=v*dt/(720000.f*4.5f/per)*16.f;
      if(v<.5f)use=1.4f*dt/3600.f;
      t->litres-=use*MULT[cfgMult]*(isDiesel(car)?.82f:GECO[cfgGrade]);
      if(t->litres<0)t->litres=0;
      dirty=true;
    }
    low=t->litres<=cap*.12f;
    if(low&&!wasLow){call<PLAY_SOUND_FRONTEND>(-1,"5_SEC_WARNING","HUD_MINI_GAME_SOUNDSET",1);say(L("Bensin menipis!","Low fuel!"));}
    wasLow=low;
    float sput=cap*.06f;if(sput>1.2f)sput=1.2f;
    // knalpot meletup: makin sering saat hampir habis
    if(low&&running&&t->litres>0&&int32_t(ms-bang)>=0){
      bang=ms+(t->litres<=sput?1500:5500);
      call<REQUEST_NAMED_PTFX_ASSET>("core");
      if(call<HAS_NAMED_PTFX_ASSET_LOADED>("core")&1){call<USE_PARTICLE_FX_ASSET>("core");
        call<START_PARTICLE_FX_NON_LOOPED_ON_ENTITY>("veh_backfire",car,F(0),F(-2),F(0),F(0),F(0),F(0),F(1.2f),0,0,0);}
    }
    if(t->litres<=0){call<SET_VEHICLE_ENGINE_ON>(car,0,1,1);if(int32_t(ms-chime)>=0){chime=ms+6000;say(L("Bensin habis","Out of fuel"));}}
  }

  bool filling=false;char prompt[96]="";
  if(!car&&!vecOk)snprintf(prompt,96,"%s",L("Posisi tidak terbaca","Position unavailable"));
  if(!car&&vecOk){
    V3 p,pump,cap;coords(me,p);bool atPump=findPump(p,pump);
    Tank* ct=tankOf(lastCar);
    bool atCap=ct&&filler(lastCar,cap)&&dist(p,cap)<1.9f;
    if(carrying){
      updateNozzle(me);if(cfgHose)hose(me);
      float d=dist(p,pumpPos);
      if(d>9){dropNozzle();say(L("Selang tertarik lepas!","The hose pulled free!"));}
      else if(atCap&&(!atPump||dist(p,cap)<dist(p,{pump.x,pump.y,p.z}))){
        snprintf(prompt,96,"%s",L("Tahan ISI untuk mengisi","Hold ISI to fill"));
        if(held){filling=true;if(!pour(*ct,lastCar,2.2f*dt,pumpPrice))held=false;}
      } else if(atPump){
        snprintf(prompt,96,"%s",L("Ketuk ISI untuk gantung nozzle","Tap ISI to hang up"));
        if(tapped){dropNozzle();held=false;char s[96];snprintf(s,96,"%.1f L - $%.0f",sessionL,sessionCost);say(s);save();}
      } else {
        snprintf(prompt,96,"%s",d>7.2f?L("Selang hampir lepas!","Hose nearly stretched!"):L("Bawa nozzle ke tutup tangki","Take the nozzle to the fuel door"));
        if(held){ // tumpahkan bensin ke tanah
          float l=1.2f*dt,u=PRICE[cfgPrice]*pumpPrice*GPRICE[cfgGrade];owed+=l*u;sessionL+=l;sessionCost+=l*u;
          static uint32_t drop=0;if(int32_t(ms-drop)>=0){drop=ms+250;call<ADD_PETROL_DECAL>(F(p.x),F(p.y),F(p.z-.9f),F(.3f),F(.5f),F(.6f));}
        }
      }
      if(cfgHazard&&carrying&&(call<IS_PED_SHOOTING>(me)&1)){
        call<ADD_EXPLOSION>(F(pumpPos.x),F(pumpPos.y),F(pumpPos.z),9,F(1),1,0,F(1),0);dropNozzle();
      }
    } else {
      bool hasCan=uint32_t(call<GET_SELECTED_PED_WEAPON>(me))==H("WEAPON_PETROLCAN");
      bool canAtCar=hasCan&&atCap&&(!atPump||dist(p,cap)<dist(p,{pump.x,pump.y,p.z}));
      if(canAtCar&&canMode){ // sedot: tangki -> jeriken, luber ke tanah
        snprintf(prompt,96,"%s %.1f L%s",L("Tahan ISI - sedot, jeriken","Hold ISI - siphon, can"),can,can>=20?L(" (luber!)"," (spilling!)"):"");
        if(held&&ct->litres>0){
          float l=.5f*dt;if(l>ct->litres)l=ct->litres;ct->litres-=l;can+=l;dirty=true;
          if(can>20){can=20;V3 g=p;g.z-=.9f;puddle(g);}
        }
      } else if(canAtCar){
        snprintf(prompt,96,"%s %.1f L",L("Tahan ISI - tuang jeriken","Hold ISI - pour can"),can);
        if(held&&can>0){float l=.8f*dt;if(l>can)l=can;float before=ct->litres;
          filling=pour(*ct,lastCar,l,0);if(filling)can-=ct->litres-before;}
      } else if(hasCan&&atPump){
        float unit=PRICE[cfgPrice]*stationPrice(pump)*GPRICE[cfgGrade];
        snprintf(prompt,96,"%s %.1f/20 L",L("Tahan ISI - isi jeriken","Hold ISI - fill can"),can);
        if(held&&can<20){float l=2.2f*dt;if(l>20-can)l=20-can;int money;
          if(readCash(cashStat(),money)&&money<owed+l*unit){say(L("Uang tidak cukup","Not enough money"));held=false;}
          else{can+=l;owed+=l*unit;dirty=true;}}
      } else if(atPump){
        snprintf(prompt,96,"%s $%.2f/L - %s",GNAME[cfgGrade],PRICE[cfgPrice]*stationPrice(pump)*GPRICE[cfgGrade],L("ketuk ISI ambil nozzle","tap ISI to take nozzle"));
        if(tapped){takeNozzle(pump);held=false;}
      }
    }
  } else if(car&&carrying)dropNozzle();

  // cadangan bila posisi tidak terbaca di perangkat: isi dari dalam mobil di SPBU
  if(!vecOk&&driver&&t){
    for(int i=0;i<NSTATION;++i)if(near(me,STATIONS[i].x,STATIONS[i].y,STATIONS[i].z,12)){
      snprintf(prompt,96,"%s",L("Mode sederhana: berhenti, tahan ISI","Simple mode: stop, hold ISI"));
      if(held&&real(uint32_t(call<GET_ENTITY_SPEED>(car)))<1){filling=pour(*t,car,2.2f*dt,STATIONS[i].price);}
      break;
    }
  }

  settle();blipsUpdate(me,low);
  Tank* shown=tankOf(car?car:(carrying||filling?lastCar:0));
  if(shown)gauge(car?car:lastCar,*shown);
  if(prompt[0])text(prompt,.36f,.86f,.34f);
  if(filling){char s[96];snprintf(s,96,"%.1f L   $%.0f",sessionL,sessionCost);rect(.5f,.12f,.2f,.055f,0,0,0,170);text(s,.43f,.103f,.45f);}
  if(int32_t(noteUntil-ms)>0)text(note,.36f,.80f,.36f);
  if(menuOpen)drawMenu();
  if(dirty&&ms-lastSave>10000){lastSave=ms;save();}
}

static bool layout(){
  return touchButton(1,"ISI",.835f,.26f,.10f,.09f)&&touchButton(2,"MENU",.60f,.07f,.09f,.065f);
}
D4_TOUCH(layout)
#define ID(n) n,
D4_PLUGIN_V2(init,tick,0,NATIVES(ID) )
