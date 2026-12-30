// Fumes (inti) untuk D4 Horizon, ARM64. Port tulis-ulang dari mod MIT "Fumes" (lihat LICENCE.txt).
#include "d4.hpp"
#include "d4_touch.hpp"
#include <stdio.h>
#include <string.h>
using namespace d4;

// ---- setelan ----
constexpr float TANK=60.f, BIKE_TANK=16.f, PRICE=1.55f, FILL_LPS=2.2f, IDLE_LPH=1.4f;
constexpr float DIST_SCALE=20.f;          // 1 km di game dihitung 20 km
constexpr float STATION_RADIUS=25.f;
constexpr float SOS_LITRES=6.f;           // bensin darurat di luar SPBU, harga 2x
constexpr float GX=0.012f, GY=0.89f, GH=0.16f, GW=0.008f;   // posisi gauge

struct Station{float x,y,z,price;};
static const Station ST[]={
{263.89f,-1261.31f,28.29f,1.02f},{1039.96f,2671.13f,38.55f,1.08f},{1207.26f,2660.18f,36.2f,1.06f},{2539.69f,2594.19f,36.94f,1.1f},{2679.86f,3263.95f,54.24f,1.05f},
{2005.06f,3773.89f,31.4f,1.03f},{1687.16f,4929.39f,41.08f,1.01f},{1701.31f,6416.03f,31.86f,1.12f},{179.86f,6602.84f,30.87f,1.07f},{-94.46f,6419.59f,30.54f,1.07f},
{-2554.99f,2334.4f,32.62f,1.09f},{-1800.38f,803.66f,137.65f,1.14f},{-1437.62f,-276.75f,45.2f,1.16f},{-2096.24f,-320.29f,12.16f,1.13f},{-724.62f,-935.16f,18.21f,0.99f},
{-526.02f,-1211.0f,17.18f,0.97f},{-70.21f,-1761.79f,28.53f,0.95f},{265.65f,2606.46f,43.98f,1.08f},{842.78f,-1019.5f,27.19f,1.0f},{1208.95f,-1402.57f,34.22f,0.98f},
{1181.38f,-330.85f,68.31f,1.11f},{620.84f,268.1f,102.09f,1.15f},{2581.32f,362.04f,107.46f,1.09f},{-319.29f,-1471.72f,29.42f,0.96f},{1785.3f,3330.55f,41.35f,1.04f}};
constexpr int NST=sizeof(ST)/sizeof(ST[0]);
// L/100km per kelas kendaraan 0..22 (dari Fumes.ini). 0 = tanpa bensin (sepeda, kapal, udara, kereta).
static const float USE[23]={7.5f,9,13.5f,10.5f,16.5f,14,13,20,4.5f,16,30,22,13,0,0,0,0,20,14,35,32,0,22};
static const char* ELECTRIC[]={"voltic","voltic2","surge","dilettante","dilettante2","khamelion","caddy","caddy2","caddy3","airtug","neon","raiden","cyclone","tezeract","iwagen","imorgon","omnisegt","virtue","powersurge"};

// ---- simpan data ----
struct Rec{uint32_t key; float litres; uint32_t used;};
constexpr int NREC=256;
static Rec recs[NREC];
static uint32_t useCounter=0;
static bool dirty=false;
static bool path(char* p,size_t n,const char* name){
    if(!api->directory)return false;
    int r=snprintf(p,n,"%s/%s",api->directory,name);
    return r>0 && size_t(r)<n;
}
static void load(){
    memset(recs,0,sizeof(recs)); useCounter=0; dirty=false;
    char p[512]; if(!path(p,sizeof p,"fumes_tanks.txt"))return;
    FILE* f=fopen(p,"r"); if(!f)return;
    unsigned k; float l; int i=0;
    while(i<NREC && fscanf(f,"%u %f",&k,&l)==2) if(k && l>=0 && l<=TANK){recs[i]={k,l,++useCounter};++i;}
    fclose(f);
}
static void save(){
    char p[512],t[512];
    if(!dirty||!path(p,sizeof p,"fumes_tanks.txt")||!path(t,sizeof t,"fumes_tanks.tmp"))return;
    FILE* f=fopen(t,"w"); if(!f)return;
    for(const Rec& r:recs) if(r.key) fprintf(f,"%u %.3f\n",r.key,r.litres);
    if(fclose(f)==0 && rename(t,p)==0)dirty=false;
}
static Rec* tank(uint32_t key,float cap){
    Rec* old=&recs[0];
    for(Rec& r:recs){
        if(r.key==key){r.used=++useCounter;return &r;}
        if(r.used<old->used)old=&r;
    }
    // Kendaraan baru: isi acak-tetap 18%..85%.
    *old={key,cap*(0.18f+0.67f*float((key>>8)%1000)/999.f),++useCounter};
    dirty=true; return old;
}

// ---- pembantu game ----
static uint32_t joaat(const char* s){return uint32_t(call<GET_HASH_KEY>(s));}
static void text(const char* s,float x,float y,float scale){
    call<SET_TEXT_SCALE>(bits(scale),bits(scale));
    call<SET_TEXT_OUTLINE>();
    call<BEGIN_TEXT_COMMAND_DISPLAY_TEXT>("STRING");
    call<ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME>(s);
    call<END_TEXT_COMMAND_DISPLAY_TEXT>(bits(x),bits(y),0);
}
static void rect(float x,float y,float w,float h,int r,int g,int b,int a){
    call<DRAW_RECT>(bits(x),bits(y),bits(w),bits(h),r,g,b,a,0);
}
static int stationAt(int entity){
    for(int i=0;i<NST;++i)
        if(call<IS_ENTITY_AT_COORD>(entity,bits(ST[i].x),bits(ST[i].y),bits(ST[i].z),bits(STATION_RADIUS),bits(STATION_RADIUS),bits(8.f),0,1,0)&0xff)return i;
    return -1;
}
static uint32_t cashStat(int ped){
    const uint32_t m=uint32_t(call<GET_ENTITY_MODEL>(ped));
    if(m==joaat("player_zero"))return joaat("SP0_TOTAL_CASH");
    if(m==joaat("player_one"))return joaat("SP1_TOTAL_CASH");
    if(m==joaat("player_two"))return joaat("SP2_TOTAL_CASH");
    return 0;
}
static bool readCash(uint32_t stat,int& out){
    static int value; value=0;
    if(!(call<STAT_GET_INT>(stat,&value,-1)&0xff))return false;
    out=value; return true;
}

// ---- status ----
static uint32_t last=0,lastSave=0,buttonFinger=0;
static float owed=0,paid=0,filled=0;
static uint32_t payStat=0;
static int blips[NST];
static uint32_t blipCheck=0;

static void charge(int amount){
    int cash=0;
    if(amount<=0||!payStat||!readCash(payStat,cash))return;
    if(amount>cash)amount=cash;
    if(amount<=0)return;
    call<STAT_SET_INT>(payStat,cash-amount,1);
    paid+=float(amount);
}
static void finishFill(){          // bulatkan sisa tagihan saat berhenti mengisi
    if(filled<=0)return;
    charge(int(owed+0.999f));
    owed=0;filled=0;paid=0;payStat=0;
    dirty=true;save();
}
static void makeBlips(){
    for(int i=0;i<NST;++i){
        if(blips[i] && (call<DOES_BLIP_EXIST>(blips[i])&0xff))continue;
        blips[i]=int(call<ADD_BLIP_FOR_COORD>(bits(ST[i].x),bits(ST[i].y),bits(ST[i].z)));
        if(!blips[i])continue;
        call<SET_BLIP_SPRITE>(blips[i],361);
        call<SET_BLIP_SCALE>(blips[i],bits(0.7f));
        call<SET_BLIP_AS_SHORT_RANGE>(blips[i],1);
    }
}

static bool layout(){return touchButton(1,"ISI",.86f,.45f,.16f,.11f);}
D4_TOUCH(layout)

static bool init(){
    if(!touchApi)return false;
    load(); memset(blips,0,sizeof(blips));
    last=lastSave=blipCheck=0;buttonFinger=0;owed=paid=filled=0;payStat=0;
    return true;
}
static void tick(uint32_t now){
    float dt=last?float(now-last)/1000.f:0.f;
    if(dt>0.25f)dt=0.25f;
    last=now;
    TouchEvent e{};
    for(int i=0;i<64 && pollTouch(e);++i){
        if(e.action==TouchCancelAll){buttonFinger=0;continue;}
        if(e.id!=1)continue;
        if(e.action==TouchDown)buttonFinger=1;
        if(e.action==TouchUp||e.action==TouchCancel)buttonFinger=0;
    }
    if(!blipCheck||now-blipCheck>5000){makeBlips();blipCheck=now?now:1;}
    if(now-lastSave>15000){save();lastSave=now;}

    const int me=ped();
    if(!me){finishFill();return;}
    const int car=int(call<GET_VEHICLE_PED_IS_IN>(me,0));
    if(!car || int(call<GET_PED_IN_VEHICLE_SEAT>(car,-1,0))!=me){finishFill();return;}
    const int cls=int(call<GET_VEHICLE_CLASS>(car));
    if(cls<0||cls>22||USE[cls]<=0){finishFill();return;}
    const uint32_t model=uint32_t(call<GET_ENTITY_MODEL>(car));
    for(const char* n:ELECTRIC) if(model==joaat(n)){finishFill();return;}
    const char* plate=reinterpret_cast<const char*>(call<GET_VEHICLE_NUMBER_PLATE_TEXT>(car));
    uint32_t key=model^2166136261u;
    for(int i=0;plate && i<16 && plate[i];++i)key=(key^uint8_t(plate[i]))*16777619u;
    if(!key)key=1;
    const float cap=cls==8?BIKE_TANK:TANK;
    static uint32_t current=0;
    if(current!=key){finishFill();current=key;}
    Rec* t=tank(key,cap);
    if(t->litres>cap)t->litres=cap;

    float speed=real(uint32_t(call<GET_ENTITY_SPEED>(car)));
    if(!(speed>=0 && speed<200))speed=0;
    const int st=stationAt(car);
    const bool stopped=speed<0.5f;
    bool filling=false;

    const float limit=st>=0?cap:SOS_LITRES;
    const float price=st>=0?PRICE*ST[st].price:PRICE*2.f;
    if(buttonFinger && stopped && t->litres<limit){
        const uint32_t stat=cashStat(me);
        int cash=0;
        if(stat && readCash(stat,cash) && float(cash)>owed){
            payStat=stat;
            float add=FILL_LPS*dt;
            if(add>limit-t->litres)add=limit-t->litres;
            const float affordable=(float(cash)-owed)/price;
            if(add>affordable)add=affordable;
            t->litres+=add;filled+=add;owed+=add*price;dirty=true;
            const int whole=int(owed);
            if(whole>0){charge(whole);owed-=float(whole);}
            call<SET_VEHICLE_ENGINE_ON>(car,0,1,1);
            filling=true;
        }
    }
    if(!filling){
        const bool wasFilling=filled>0;
        finishFill();
        if(wasFilling && t->litres>0)call<SET_VEHICLE_ENGINE_ON>(car,1,0,0);
        if(t->litres>0){
            float burn=speed>1.f ? speed*dt/100000.f*USE[cls]*DIST_SCALE : IDLE_LPH*dt/3600.f;
            t->litres-=burn<t->litres?burn:t->litres;
            dirty=true;
        }
    }
    if(t->litres<=0)call<SET_VEHICLE_ENGINE_ON>(car,0,1,1);

    // gauge
    const float frac=t->litres/cap;
    rect(GX,GY-GH/2,GW+0.003f,GH+0.006f,0,0,0,170);
    const bool low=frac<0.12f;
    rect(GX,GY-GH*frac/2,GW,GH*frac,low?220:240,low?50:180,40,230);
    char line[96];
    snprintf(line,sizeof line,"%.1f L",t->litres);
    text(line,GX-0.006f,GY+0.008f,0.28f);
    if(filling){
        snprintf(line,sizeof line,"Mengisi %.1f L  -  $%d",filled,int(paid));
        text(line,0.40f,0.82f,0.45f);
    }else if(st>=0){
        if(!stopped)snprintf(line,sizeof line,"SPBU: berhentikan kendaraan");
        else snprintf(line,sizeof line,"SPBU $%.2f/L - tahan ISI",price);
        text(line,0.40f,0.82f,0.45f);
    }else if(t->litres<=0){
        text("Bensin habis - tahan ISI (darurat, 2x)",0.36f,0.82f,0.45f);
    }
}
D4_PLUGIN_V2(init,tick,0,PLAYER_PED_ID,GET_VEHICLE_PED_IS_IN,GET_PED_IN_VEHICLE_SEAT,GET_ENTITY_MODEL,GET_ENTITY_SPEED,IS_ENTITY_AT_COORD,GET_VEHICLE_CLASS,GET_VEHICLE_NUMBER_PLATE_TEXT,SET_VEHICLE_ENGINE_ON,GET_HASH_KEY,STAT_GET_INT,STAT_SET_INT,ADD_BLIP_FOR_COORD,DOES_BLIP_EXIST,SET_BLIP_SPRITE,SET_BLIP_SCALE,SET_BLIP_AS_SHORT_RANGE,DRAW_RECT,SET_TEXT_SCALE,SET_TEXT_OUTLINE,BEGIN_TEXT_COMMAND_DISPLAY_TEXT,ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME,END_TEXT_COMMAND_DISPLAY_TEXT)
