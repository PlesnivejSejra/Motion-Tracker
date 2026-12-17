#pragma once
#include "esphome/components/display/display.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

// Local filter and rendering only. UART/protocol, Wi-Fi, API and OTA are native ESPHome.
// Distances retain the MR24HPC1's coarse 0.5 m steps. No angular location is inferred.
class TrackerUI {
 public:
  uint32_t last_frame{0}, frame_count{0};
  float static_energy{NAN}, static_distance{NAN}, move_energy{NAN}, move_distance{NAN};
  bool contact{false};

  bool ping_due(uint32_t now, bool enabled) {
    if (!enabled || !fresh(now) || !contact) { sounding_ = false; return false; }
    // A short ping, repeated faster for closer movement.
    const uint32_t period = uint32_t(200 + std::clamp(move_distance, 0.5f, 4.0f)*250);
    if (!sounding_ || now-last_ping_ >= period) {
      sounding_ = true; last_ping_ = now; return true;
    }
    return false;
  }

  void tune(float on, float off, uint32_t hold, uint32_t scan) {
    on_ = std::max(1.0f, on);
    off_ = std::min(std::max(0.0f, off), on_ - 1.0f);
    hold_ = hold; scan_ = std::max(uint32_t(100), scan);
  }
  bool fresh(uint32_t now) const { return frame_count && now-last_frame < 2000; }
  void tick(uint32_t now) {
    if (!fresh(now)) { contact = false; candidate_ = false; }
    if (contact && now-last_strong_ > hold_) contact = false;
  }
  void frame(uint32_t now, float se, float sd, float me, float distance) {
    if (!std::isfinite(me) || !std::isfinite(distance)) return;
    last_frame = now; ++frame_count;
    static_energy = se; static_distance = sd; move_energy = me; move_distance = distance;
    bool valid = distance > 0 && distance <= 4.0f;
    if (valid && me >= on_) {
      if (!candidate_) { candidate_ = true; candidate_at_ = now; }
      if (now-candidate_at_ >= 100) contact = true;
      last_strong_ = now;
    } else {
      candidate_ = false;
      if (contact && valid && me >= off_) last_strong_ = now;
    }
    tick(now);
  }

  void draw(esphome::display::Display &d, uint32_t now, bool presence_known,
            bool presence, bool enabled, bool animate, bool static_marker) {
    using esphome::Color;
    const Color black(0,0,0),green(0,255,0),dim(0,64,0),cyan(0,255,255),yellow(255,255,0);
    d.fill(black);
    if (!enabled) return;
    tick(now);
    bool live = fresh(now);
    if (now-last_scan_ >= scan_) {
      last_scan_ = now;
      shown_static_ = live && presence_known && presence && static_marker &&
          std::isfinite(static_distance) && static_distance>0 && static_distance<=4.0f &&
          static_energy>0 ? static_distance : 0;
      shown_move_ = live && contact ? move_distance : 0;
    }
    text(d,0,0,"MOTION TRACKER",green);
    text(d,0,12,!frame_count ? "WAITING FOR RADAR" : !live ? "RADAR DATA TIMEOUT" :
         contact ? "MOTION DETECTED" : "NO MOTION",green);
    text(d,0,23,presence_known && live ? (presence ? "PRESENCE: YES" : "PRESENCE: NO") :
         "PRESENCE: ?",green);
    for (int r=16;r<=80;r+=16) arc(d,r,dim);
    d.line(64,33,64,103,dim);
    if (animate) arc(d,std::min(80,1+int((now-last_scan_)*79/scan_)),green);
    if (live && shown_static_>0 && static_marker)
      d.circle(64,102-int(shown_static_*16),3,cyan);
    if (live && shown_move_>0 && contact) {
      int y=102-int(shown_move_*16);
      d.circle(64,y,7,Color(96,96,0));
      d.filled_circle(64,y,4,yellow);d.draw_pixel_at(63,y-1,Color(255,255,255));
    }
    char line[24];
    if (live && shown_static_>0 && static_marker) std::snprintf(line,sizeof(line),"STATIC %.1fM",shown_static_);
    else std::snprintf(line,sizeof(line),"STATIC --");
    text(d,0,107,line,cyan);
    if (live && shown_move_>0 && contact) std::snprintf(line,sizeof(line),"MOVE   %.1fM",shown_move_);
    else std::snprintf(line,sizeof(line),"MOVE   --");
    text(d,0,118,line,yellow);
  }
 private:
  float on_{40}, off_{25}, shown_static_{0}, shown_move_{0};
  uint32_t hold_{600}, scan_{500}, last_strong_{0}, candidate_at_{0}, last_scan_{0};
  bool candidate_{false};
  bool sounding_{false};
  uint32_t last_ping_{0};
  static void arc(esphome::display::Display &d,int r,esphome::Color color) {
    constexpr float pi=3.14159265358979323846f;
    for(int a=30;a<150;a+=3) {
      float a1=a*pi/180,a2=(a+3)*pi/180;
      d.line(64+std::cos(a1)*r,102-std::sin(a1)*r,
             64+std::cos(a2)*r,102-std::sin(a2)*r,color);
    }
  }
  // Small fixed 5x7 glyphs keep the device independent of downloaded fonts.
  static void text(esphome::display::Display &d,int x,int y,const char *s,esphome::Color color) {
    static const uint8_t letters[26][5]={
      {126,17,17,17,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
      {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
      {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
      {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
      {62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},
      {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},
      {7,8,112,8,7},{97,81,73,69,67}};
    static const uint8_t digits[10][5]={
      {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},
      {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
      {54,73,73,73,54},{6,73,73,41,30}};
    for(;*s && x<128;++s,x+=6) {
      uint8_t glyph[5]={};const uint8_t *g=glyph;
      if(*s>='A'&&*s<='Z')g=letters[*s-'A'];
      else if(*s>='0'&&*s<='9')g=digits[*s-'0'];
      else if(*s=='-')for(auto &c:glyph)c=8;
      else if(*s=='.')glyph[2]=96;
      else if(*s==':')glyph[2]=54;
      else if(*s=='?'){glyph[0]=2;glyph[1]=1;glyph[2]=81;glyph[3]=9;glyph[4]=6;}
      for(int col=0;col<5;++col)for(int row=0;row<7;++row)
        if(g[col]&(1<<row))d.draw_pixel_at(x+col,y+row,color);
    }
  }
};

inline TrackerUI &tracker_state() { static TrackerUI state; return state; }
