// Temporary: savetest fuzz|trim|clip|ring, built against the old and the new sources
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include <obs.hpp>
#include <util/bmem.h>
#define private public
#include "managers/packet-ring.cpp"
#undef private
#include "utils/video-trimmer.hpp"
#include "utils/clip-writer.hpp"
static const char*base(const char*p){const char*r=p;for(;*p;p++)if(*p=='/'||*p=='\\')r=p+1;return r;}
using namespace ReplayBufferPro; using C=std::chrono::steady_clock;
static double ms(C::time_point a){return std::chrono::duration<double,std::milli>(C::now()-a).count();}
static double med(std::vector<double> v){std::sort(v.begin(),v.end());return v[v.size()/2];}
static void quiet(int,const char*,va_list,void*){}
static encoder_packet mk(AVPacket*p,AVStream*s,int vi){
  long*m=(long*)bmalloc(sizeof(long)+p->size);*m=1;memcpy(m+1,p->data,p->size);
  encoder_packet e{};e.data=(uint8_t*)(m+1);e.size=p->size;bool v=p->stream_index==vi;
  e.type=v?OBS_ENCODER_VIDEO:OBS_ENCODER_AUDIO;e.track_idx=v?0:p->stream_index-1;e.keyframe=p->flags&1;
  AVRational tb=v?AVRational{1,60}:AVRational{1,s->codecpar->sample_rate};
  e.pts=av_rescale_q(p->pts,s->time_base,tb);e.dts=av_rescale_q(p->dts,s->time_base,tb);
  static long n=0;if(v)e.dts=n++-2;e.timebase_num=1;e.timebase_den=tb.den;e.dts_usec=av_rescale_q(e.dts,tb,{1,1000000});e.sys_dts_usec=e.dts_usec;return e;}
template<class T> auto vd(const char*p,int)->decltype(T::getVideoDuration(std::string(p))){return T::getVideoDuration(p);}
template<class T> auto vd(const char*p,long)->decltype(T::getDuration(std::string(p),false)){return T::getDuration(p,false);}
static double dur_(const char*p){return vd<VideoTrimmer>(p,0);}
template<class V> auto wr(const char*o,const ClipStreams&s,const V&P,int)->decltype(ClipWriter::write(o,s,P)){return ClipWriter::write(o,s,P);}
template<class V> ClipWriteResult wr(const char*o,const ClipStreams&s,const V&P,long){std::vector<const encoder_packet*> l;for(auto&p:P)l.push_back(&p);return ClipWriter::write(o,s,*(typename std::conditional<true,std::vector<const encoder_packet*>,V>::type*)&l);}
template<class R> size_t cnt(R&r,decltype(r.packets)*){return r.packets.size();}
template<class R> size_t cnt(R&r,decltype(r.groups)*){size_t n=0;for(auto&g:r.groups)n+=g.data->packets.size();return n;}
template<class T> auto rel(T&p,int)->decltype(p.release()){p.release();}
template<class T> auto rel(T&p,long)->decltype(p.groups.clear()){p.groups.clear();}
template<class T,class F> auto eachp(T&p,F f,int)->decltype((void)p.packets.size()){for(auto&q:p.packets)f(q);}
template<class T,class F> auto eachp(T&p,F f,long)->decltype((void)p.groups.size()){for(auto&g:p.groups)for(auto&q:g->packets)f(q);}
int main(int c,char**a){
  base_set_log_handler(quiet,nullptr);av_log_set_level(AV_LOG_ERROR);std::string m=a[1];
  if(m=="fuzz"){ // seeds: packet stream -> every clip taken, printed for diffing builds
    for(int sd=0;sd<atoi(a[2]);sd++){srand(sd);auto rn=[&](int n){return rand()%n;};std::vector<uint64_t> rd;PacketRing R([&](uint64_t i){rd.push_back(i);});
      R.maxTimeUsec=(5+rn(60))*1000000LL;R.maxSizeBytes=rn(3)?0:(200+rn(4000))*1000LL;int gop=1+rn(200);bool vfr=rn(2);long long t=rn(1000000),serial=0,tick=0;std::vector<std::pair<uint64_t,int>> open;
      for(int i=0;i<12000;i++){bool v=i%5<2;encoder_packet e{};int sz=8+rn(v?2000:300);long*mm=(long*)bmalloc(sizeof(long)+sz);*mm=1;e.data=(uint8_t*)(mm+1);*(int*)e.data=serial++;e.size=sz;e.type=v?OBS_ENCODER_VIDEO:OBS_ENCODER_AUDIO;e.track_idx=v?0:rn(2);
        if(v){e.keyframe=(tick%gop)==0||(vfr&&!rn(97));tick++;}t+=v?16667:rn(3);if(!rn(6000)){t=0;}e.dts_usec=t-(v?0:rn(9000));e.sys_dts_usec=(long long)i*7000;
        R.push(&e);obs_encoder_packet_release(&e);
        if(!rn(400))open.push_back({R.beginCapture((long long)i*7000+rn(300000)),1+rn(40)});
        if(!rn(5000)){R.clear();open.clear();rd.clear();}
        if(!rn(20)&&!rd.empty()){auto id=rd.front();rd.erase(rd.begin());for(auto&o:open)if(o.first==id){bool cv=R.covers(o.second);auto r=R.takeCapture(id,o.second);unsigned h=0;size_t n=0;eachp(r.packets,[&](const encoder_packet&q){h=h*31+*(int*)q.data;n++;},0);printf("%d %d %d %s n=%zu h=%x %.6f %.6f cv%d\n",sd,i,o.second,r.reason.c_str(),n,h,r.clipSeconds,r.bufferedSeconds,cv);}}}}
    printf("bnum %ld\n",bnum_allocs());return 0;}
  if(m=="trim"){ // in out dur offset runs cold
    int dur=atoi(a[4]);double off=atof(a[5]);int n=atoi(a[6]);
    std::vector<double> T,V;TrimResult r;double d=0;
    for(int i=0;i<n;i++){std::remove(a[3]);auto t=C::now();
      r=VideoTrimmer::trimToWindow(a[2],a[3],dur,off);T.push_back(ms(t));t=C::now();d=dur_(a[3]);V.push_back(ms(t));}
    printf("trim %-18s ok=%d dur=%.2f n=%d | trim %.1f ms verify %.2f ms\n",base(a[2]),r.success,d,n,med(T),med(V));return !r.success;}
  AVFormatContext*ic=nullptr;avformat_open_input(&ic,a[2],0,0);avformat_find_stream_info(ic,0);
  std::vector<encoder_packet> P;AVPacket*p=av_packet_alloc();
  if(m=="clip"){ // in out dur runs
    double dur=atof(a[4]);while(av_read_frame(ic,p)>=0){P.push_back(mk(p,ic->streams[p->stream_index],0));bool end=P.back().dts_usec>dur*1e6;av_packet_unref(p);if(end)break;}
    ClipStreams s;auto*vp=ic->streams[0]->codecpar;s.video.codec=avcodec_get_name(vp->codec_id);s.video.fpsNum=60;s.video.fpsDen=1;s.video.width=vp->width;s.video.height=vp->height;s.video.bitrate=40000;s.video.extradata.assign(vp->extradata,vp->extradata+vp->extradata_size);
    s.audioCodec="aac";for(unsigned i=1;i<ic->nb_streams;i++){ClipAudioInfo t;auto*q=ic->streams[i]->codecpar;t.name="Track"+std::to_string(i);t.extradata.assign(q->extradata,q->extradata+q->extradata_size);t.bitrate=160;t.sampleRate=q->sample_rate;t.frameSize=1024;t.channels=q->ch_layout.nb_channels;s.audio.push_back(t);}
    if(c>6)s.muxerSettings=a[6];
    int n=atoi(a[5]);std::vector<double>T,V;ClipWriteResult r;double d=0;
    for(int i=0;i<n;i++){std::remove(a[3]);auto t=C::now();r=wr(a[3],s,P,0);T.push_back(ms(t));t=C::now();d=dur_(a[3]);V.push_back(ms(t));}
    printf("clip %-18s ok=%d dur=%.2f pk=%zu | write %.1f ms verify %.2f ms\n",base(a[3]),r.success,d,P.size(),med(T),med(V));return !r.success;}
  // ring in minutes dur : 10s of packets replayed with rising timestamps, buffer full
  double mins=atof(a[3]);int dur=atoi(a[4]);
  while(av_read_frame(ic,p)>=0){P.push_back(mk(p,ic->streams[p->stream_index],0));av_packet_unref(p);}
  std::vector<uint64_t> ready;PacketRing R([&](uint64_t i){ready.push_back(i);});R.maxTimeUsec=mins*60e6;
  long long base=0;std::vector<double> t1;double tot=0;
  auto loop=[&](bool meas){for(auto q:P){q.dts_usec+=base;q.sys_dts_usec+=base;auto t=C::now();R.push(&q);if(meas){double u=ms(t)*1e3;t1.push_back(u);tot+=u;}}base+=10000000;};
  while(base<mins*60e6+20e6)loop(false);
  for(int i=0;i<30;i++)loop(true);
  std::sort(t1.begin(),t1.end());
  printf("ring %gmin packets=%zu sizeof=%zu push avg %.3f us p99 %.2f p99.9 %.2f max %.2f us\n",mins,cnt(R,0),sizeof(encoder_packet),tot/t1.size(),t1[t1.size()*.99],t1[t1.size()*.999],t1.back());
  std::vector<double> K,RL,CV,MX;
  for(int i=0;i<15;i++){auto id=R.beginCapture(base);loop(false);
    // contention: pusher thread during take
    std::atomic<bool> stop{false};double mx=0;std::thread th([&]{while(!stop){auto t=C::now();{std::lock_guard<std::mutex> l(R.mutex);}mx=std::max(mx,ms(t)*1e3);std::this_thread::sleep_for(std::chrono::microseconds(20));}});
    auto t=C::now();auto r=R.takeCapture(id,dur);K.push_back(ms(t));stop=true;th.join();MX.push_back(mx);if(!r.success){puts(r.reason.c_str());return 1;}
    t=C::now();rel(r.packets,0);RL.push_back(ms(t));t=C::now();R.covers(dur);CV.push_back(ms(t));}
  printf("  takeCapture(%ds) main thread %.2f ms, release %.2f ms, covers %.4f ms, longest lock wait med %.0f us max %.0f us\n",dur,med(K),med(RL),med(CV),med(MX),*std::max_element(MX.begin(),MX.end()));
}
