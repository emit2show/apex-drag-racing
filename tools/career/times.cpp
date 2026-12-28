// Tabela: carro, preparacao -> tempo total (reacao + percurso) em 1/4, 1/2 e 1 milha
#include "core/game_db.h"
#include "physics/drag_physics.h"
#include "physics/car_class.h"
#include <cstdio>
#include <cmath>
#include <atomic>
#include <thread>
#include <mutex>
using namespace drag;
int main(int c,char**v){GameDatabase db;std::string e;if(!db.LoadAll(e)){puts(e.c_str());return 1;}
 const auto&cars=db.Cars();std::atomic<size_t> next{0};std::mutex m;size_t lim=c>1?atoi(v[1]):cars.size();
 const char*fis[]={"fi_stock","fi_single_street","fi_twin_street","fi_sc_roots","fi_single_pro","fi_twin_pro","fi_sc_pro"};
 struct P{float skill;const char*nos;};
 auto work=[&]{for(size_t i;(i=next++)<lim;){const CarDef&cd=cars[i];if(!cd.version_of.empty())continue;const EngineDef*g=db.FindEngine(cd.stock_engine_id);bool boosted=g->stock_boost_bar>.05f;
  for(int st=0;st<4;st++)for(int fi=0;fi<7;fi++){if(fi&&st==0&&fi>1)continue;if(fi>3&&st<2)continue;if(boosted&&fi==3)continue;if(boosted&&fi==6)continue;
   for(float bo=0;bo<2.7f;bo+=.4f){if(fi==0&&!boosted&&bo>0)break;if((fi||boosted)&&bo<.3f)continue;
    for(int gb=0;gb<2;gb++){if(gb&&st<3)break;
    for(int n=0;n<2;n++){
     RivalDef r;r.car_id=cd.id;r.mech_stage=st;r.fi_id=fis[fi];r.boost_bar=bo;r.nos_id=n==0?"nos_none":(st<2?"nos_50":(st==2?"nos_100":"nos_200"));if(gb)r.gearbox_id="gearbox_s6_seq";r.ai_skill=.80f;
     OwnedCar o=db.BuildRivalOwnedCar(r);auto s=db.ComputeCarStats(o);if(bo>s.max_boost_bar+.25f&&s.max_boost_bar>.01f)break;
     // diferencial para nao ficar no limitador
     float fd=o.tuning.final_drive;const float area=.82f*cd.chassis.width_m*cd.chassis.height_m;float vm=std::cbrt(s.peak_hp*735.5f*s.driveline_efficiency/(.6f*cd.drag_cd*area));
     float need=s.redline_rpm*.97f/(vm/cd.chassis.tire_radius_m*9.5492966f*o.tuning.gear_ratios.back());float fdl=std::min(fd,need);
     for(int d=0;d<2;d++){if(d&&fdl>fd*.995f){ }
      RivalDef q=r;q.final_drive=d?fdl:0;OwnedCar oc=db.BuildRivalOwnedCar(q);DragRaceSession ss;RaceRules rules;rules.steady_rival=rules.rival_only=true;ss.Initialize(db,oc,&oc,r.ai_skill,d?kMileM:kQuarterMileM,rules);
      const int pi=PerformanceIndex(db,oc);float tq=0,th=0,tm=0;bool bl=false;
      for(int k=0;k<120*75&&!ss.Opponent().finished;k++){ss.StepFixed(db,VehicleControlInput{});if(ss.Opponent().engine_blown){bl=true;break;}}
      auto&t=ss.Opponent().telemetry;float rt=t.reaction_time_sec;if(t.time_quarter_sec>0)tq=t.time_quarter_sec+rt;if(t.time_half_sec>0)th=t.time_half_sec+rt;if(t.time_mile_sec>0)tm=t.time_mile_sec+rt;
      std::lock_guard<std::mutex> l(m);
      if(!d)printf("%d|%d|%s|%.1f|%s|%s|q|0|%.3f|%.0f|%d\n",cd.number,st,fis[fi],r.boost_bar,r.nos_id.c_str(),r.gearbox_id.c_str(),tq,s.peak_hp,pi);
      else {if(th>0)printf("%d|%d|%s|%.1f|%s|%s|h|%.3f|%.3f|%.0f|%d\n",cd.number,st,fis[fi],r.boost_bar,r.nos_id.c_str(),r.gearbox_id.c_str(),fdl,th,s.peak_hp,pi);if(tm>0&&!bl)printf("%d|%d|%s|%.1f|%s|%s|m|%.3f|%.3f|%.0f|%d\n",cd.number,st,fis[fi],r.boost_bar,r.nos_id.c_str(),r.gearbox_id.c_str(),fdl,tm,s.peak_hp,pi);}
     }}}}}}};
 std::thread a(work),b(work);a.join();b.join();}
