/* After Ash — native headless shot runner.
   Modes:
     ./afterash shot <out.png> [t=seconds] [w h] [seed]
     ./afterash script <script.txt> <outdir> [w h]   (see SCRIPT.md / --help)
   Scripted stdin moves stand in for touch input until the windowed build:
     walk <dx> <dz> <seconds>     move in world direction (dx,dz)
     walkrel <fwd> <strafe> <seconds>  camera-relative (fwd=+away)
     wait <seconds>
     lamp <on|off>
     warm <0..1>
     snap <name.png>              render PNG at current sim time
     seed <value>                 reseed world (rebuild)
   Default: 768x432 landscape; script from stdin, shots to ./shots/. */
#include "core/math.hpp"
#include "game/world.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <sys/stat.h>

using namespace aa;

static void mkdirp(const char* p){ mkdir(p, 0777); }
static void mkdirAll(const std::string& path){
  std::string cur;
  for(char c : path){ cur += c; if(c=='/') mkdirp(cur.c_str()); }
  mkdirp(path.c_str());
}

static bool parseVec(const char* s, float& out){ if(!s) return false; char* e=nullptr; out=std::strtof(s,&e); return e!=s; }

/* Optional W/H overrides: accept only strictly positive dimensions, else
   keep the caller's defaults (768x432). */
static bool parsePosInt(const char* s, int& out){
  if(!s) return false;
  char* e=nullptr;
  long v=std::strtol(s,&e,10);
  if(e==s || v<=0 || v>65536) return false;
  out=(int)v;
  return true;
}
static bool applyDims(const char* ws, const char* hs, int& W, int& H){
  int w=0,h=0;
  if(parsePosInt(ws,w) && parsePosInt(hs,h)){ W=w; H=h; return true; }
  return false;
}

int main(int argc, char** argv){
  if(argc>=2 && (!std::strcmp(argv[1],"--help") || !std::strcmp(argv[1],"-h"))){
    std::printf(
      "usage:\n"
      "  afterash shot out.png [t] [w] [h] [seed]\n"
      "  afterash script [script.txt] [outdir] [w] [h]\n"
      "  default resolution: 768x432 (landscape 16:9); w/h must be >0\n"
      "script commands (stdin if no file):\n"
      "  walk dx dz seconds | wait seconds | lamp on|off | warm 0..1\n"
      "  snap name.png | seed value\n"
      "  env AA_SCENE=ridge selects the Deathzone ridge scene\n");
    return 0;
  }
  std::string mode = argc>=2 ? argv[1] : "shot";
  bool ridgeMode=false;
  { const char* s=std::getenv("AA_SCENE"); if(s && !std::strcmp(s,"ridge")) ridgeMode=true; }
  World world;
  std::string err;
  int W=768, H=432; uint64_t seed=12345;
  std::string outPath;

  if(mode=="shot"){
    outPath = argc>=3 ? argv[2] : "shot.png";
    float t = argc>=4 ? std::strtof(argv[3],nullptr) : 6.f;
    if(argc>=6) applyDims(argv[4], argv[5], W, H);
    if(argc>=7) seed=std::strtoull(argv[6],nullptr,10);
    if(!world.init(W,H,seed,&err,ridgeMode)){ std::fprintf(stderr,"init failed: %s\n", err.c_str()); return 1; }
    if(ridgeMode) world.lampOn = true; /* Instagram ridge look: headlamp ON by default */
    /* pre-roll simulation so snow/fire phase matches a live session at time t */
    float remain=t;
    while(remain>0){ float h=std::min(remain, 1.f/30.f); world.advance(h); remain-=h; }
    world.stepAndDraw(1.f/60.f);
    Image img = world.renderToImage();
    if(!savePNG(img, outPath.c_str())){ std::fprintf(stderr,"save failed: %s\n", outPath.c_str()); return 1; }
    std::printf("wrote %s (%dx%d)\n", outPath.c_str(), img.w, img.h);
    world.shutdown();
    return 0;
  }

  if(mode=="script"){
    std::string scriptPath = argc>=3 ? argv[2] : "";
    std::string outDir = argc>=4 ? argv[3] : "shots";
    /* Accept [w] [h] as argv[5]/argv[6] (when a slot precedes them) or,
       per usage, directly as argv[4]/argv[5]. Invalid values keep defaults. */
    bool dimsSet = false;
    if(argc>=7) dimsSet = applyDims(argv[5], argv[6], W, H);
    if(!dimsSet && argc>=6) applyDims(argv[4], argv[5], W, H);
    mkdirAll(outDir);
    if(!world.init(W,H,seed,&err,ridgeMode)){ std::fprintf(stderr,"init failed: %s\n", err.c_str()); return 1; }
    FILE* in = stdin;
    if(!scriptPath.empty() && scriptPath!="-"){
      in = std::fopen(scriptPath.c_str(),"r");
      if(!in){ std::fprintf(stderr,"cannot open script %s\n", scriptPath.c_str()); return 1; }
    }
    ScriptState cur; cur.moveDir={0,0,0}; cur.moveMag=0; cur.lampOn = ridgeMode;
    char line[512];
    float simT=0;
    int snaps=0;
    while(std::fgets(line,sizeof(line),in)){
      char cmd[64]; 
      if(std::sscanf(line,"%63s",cmd)!=1) continue;
      if(cmd[0]=='#'||cmd[0]=='\n') continue;
      if(!std::strcmp(cmd,"wait")){
        float s=0; std::sscanf(line+4,"%f",&s);
        float r=s; while(r>0){ float h=std::min(r,.016f);
          world.applyScript(cur,h); world.advance(h); r-=h; simT+=h; }
      } else if(!std::strcmp(cmd,"walk")){
        float dx=0,dz=0,s=0; std::sscanf(line+4,"%f %f %f",&dx,&dz,&s);
        Vec3 d{dx,0,dz}; float l=d.length(); if(l>1e-5f) d=d/l;
        cur.moveDir=d; cur.moveMag=std::min(1.f,l);
        float r=s; while(r>0){ float h=std::min(r,.016f);
          world.applyScript(cur,h); world.advance(h); r-=h; simT+=h; }
        cur.moveMag=0;
      } else if(!std::strcmp(cmd,"lamp")){
        cur.lampOn = std::strstr(line,"on")!=nullptr;
      } else if(!std::strcmp(cmd,"warm")){
        float v=0; std::sscanf(line+4,"%f",&v); cur.warm=std::min(1.f,std::max(0.f,v));
      } else if(!std::strcmp(cmd,"seed")){
        uint64_t v=12345; std::sscanf(line+4,"%llu",(unsigned long long*)&v);
        world.shutdown();
        if(!world.init(W,H,v,&err,ridgeMode)){ std::fprintf(stderr,"reinit failed: %s\n",err.c_str()); return 1; }
        simT=0; snaps=0;
      } else if(!std::strcmp(cmd,"snap")){
        char name[256]="shot.png"; std::sscanf(line+4,"%255s",name);
        char full[1024]; std::snprintf(full,sizeof(full),"%s/%s",outDir.c_str(),name);
        world.stepAndDraw(1.f/60.f);
        Image img=world.renderToImage();
        if(!savePNG(img,full)){ std::fprintf(stderr,"save failed %s\n",full); return 1; }
        std::printf("snap %s t=%.2f\n",full,simT); snaps++;
      } else {
        std::fprintf(stderr,"unknown command: %s\n",cmd);
      }
    }
    if(in!=stdin) std::fclose(in);
    std::printf("done: %d snap(s), sim %.2fs\n", snaps, simT);
    world.shutdown();
    return 0;
  }

  std::fprintf(stderr,"unknown mode '%s' (try --help)\n", mode.c_str());
  return 2;
}
