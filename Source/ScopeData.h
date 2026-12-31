#pragma once
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <limits>
namespace rumble {
enum ScopeFlags : uint32_t { onset=1, synced=2, playing=4, discontinuity=8 };
struct ScopeFrame {
    uint64_t sample=0;
    double ppq=0,barStart=std::numeric_limits<double>::quiet_NaN();
    float kickL=0,kickR=0,wetL=0,wetR=0,duck=1;
    float rate=48000,bpm=120,barBeats=4,duckHz=250;
    uint32_t epoch=0,flags=0;
};
// Single producer (audio), single consumer (editor). Unread slots are never
// overwritten. Release/acquire transfers ownership; no shared non-atomic writes.
// Allocation happens at processor construction. A full queue drops display data,
// never audio. Sample numbers expose gaps to the consumer.
class ScopeQueue {
public:
    static constexpr uint32_t capacity=1u<<16,mask=capacity-1;
    ScopeQueue():data(new ScopeFrame[capacity]){}
    bool push(const ScopeFrame& f) noexcept {
        const auto w=write.load(std::memory_order_relaxed);
        if(w-read.load(std::memory_order_acquire)==capacity){dropped.fetch_add(1,std::memory_order_relaxed);return false;}
        data[w&mask]=f;write.store(w+1,std::memory_order_release);return true;
    }
    bool pop(ScopeFrame& f) noexcept {
        const auto r=read.load(std::memory_order_relaxed);
        if(r==write.load(std::memory_order_acquire))return false;
        f=data[r&mask];read.store(r+1,std::memory_order_release);return true;
    }
    std::atomic<uint64_t> dropped{0};
private:
    static_assert(std::atomic<uint32_t>::is_always_lock_free && std::atomic<uint64_t>::is_always_lock_free,"Scope requires lock-free atomics");
    std::unique_ptr<ScopeFrame[]> data;
    alignas(64) std::atomic<uint32_t> write{0};
    alignas(64) std::atomic<uint32_t> read{0};
};
// GUI-owned history. Raw signed samples (~21.8 s at 48 kHz) plus 64-sample
// min/max buckets (16.7 M samples: 8 bars down to ~21 BPM at 48 kHz). Neither
// trace is normalized; kick and rumble share one sample clock, so their
// relative timing is shown exactly as produced. Audio thread never touches it.
enum ScopeLane {kickL,kickR,wetL,wetR,duckLane,laneCount};
struct ScopeRange {std::array<float,laneCount> lo,hi;bool valid=false;};
class ScopeHistory {
public:
    static constexpr size_t rawCapacity=1u<<20,bucketShift=6,bucketSize=size_t(1)<<bucketShift,bucketCapacity=1u<<18;
    ScopeHistory():raw(rawCapacity),buckets(bucketCapacity){}
    void clear(){rawCount=0;bucketCount=0;hasLast=false;}
    void append(const ScopeFrame& f){
        if(hasLast&&(f.epoch!=lastFrame.epoch||f.sample!=lastFrame.sample+1||(f.flags&discontinuity)))clear();
        if(!rawCount)firstRaw=f.sample;
        const std::array<float,laneCount> v{f.kickL,f.kickR,f.wetL,f.wetR,f.duck};
        raw[size_t(f.sample%rawCapacity)]=v;
        if(rawCount<rawCapacity)++rawCount;else ++firstRaw;
        const uint64_t id=f.sample>>bucketShift;
        if(!bucketCount||id!=lastBucket){
            if(!bucketCount)firstBucket=id;
            auto& b=buckets[size_t(id%bucketCapacity)];b.lo=v;b.hi=v;b.valid=true;
            if(bucketCount<bucketCapacity)++bucketCount;else ++firstBucket;
            lastBucket=id;
        }else{auto& b=buckets[size_t(id%bucketCapacity)];for(size_t i=0;i<laneCount;++i){b.lo[i]=std::min(b.lo[i],v[i]);b.hi[i]=std::max(b.hi[i],v[i]);}}
        lastFrame=f;hasLast=true;
    }
    size_t size() const {return rawCount;}
    bool empty() const {return !hasLast;}
    const ScopeFrame& last() const {return lastFrame;}
    uint64_t oldestSample() const {return bucketCount?firstBucket<<bucketShift:firstRaw;}
    // Extrema over [from,to). Raw samples when available and short, else buckets.
    ScopeRange range(double from,double to) const {
        ScopeRange r;if(!hasLast)return r;
        const double newest=double(lastFrame.sample);
        from=std::max(from,double(oldestSample()));to=std::min(to,newest+1);
        if(to<=from)return r;
        r.lo.fill(1e9f);r.hi.fill(-1e9f);
        const uint64_t a=uint64_t(std::ceil(from)),b=uint64_t(std::ceil(to));
        if(b<=a){return r;}
        if(a>=firstRaw&&rawCount&&b-a<=bucketSize*4){
            for(uint64_t s=a;s<b;++s){const auto& v=raw[size_t(s%rawCapacity)];for(size_t i=0;i<laneCount;++i){r.lo[i]=std::min(r.lo[i],v[i]);r.hi[i]=std::max(r.hi[i],v[i]);}}
        }else{
            for(uint64_t id=a>>bucketShift;id<=(b-1)>>bucketShift;++id){if(id<firstBucket)continue;const auto& q=buckets[size_t(id%bucketCapacity)];for(size_t i=0;i<laneCount;++i){r.lo[i]=std::min(r.lo[i],q.lo[i]);r.hi[i]=std::max(r.hi[i],q.hi[i]);}}
        }
        r.valid=r.lo[0]<=r.hi[0];return r;
    }
    // Host-synchronized window: spanBeats quarter notes anchored to the host
    // bar origin. Uses the host's tempo and time signature (via barBeats).
    struct Window {double start=0,length=1,now=0;bool valid=false,limited=false;};
    Window hostWindow(double spanBeats) const {
        Window w;if(!hasLast||!(lastFrame.flags&synced))return w;
        const auto& f=lastFrame;const double samplesPerBeat=60.0/f.bpm*f.rate;
        const double offset=std::isfinite(f.barStart)?std::fmod(f.barStart,double(f.barBeats)):0.0;
        const double anchor=std::floor((f.ppq-offset+1e-9)/spanBeats)*spanBeats+offset;
        w.length=spanBeats*samplesPerBeat;w.now=double(f.sample);w.start=w.now-(f.ppq-anchor)*samplesPerBeat;
        w.limited=w.length>double(bucketCapacity*bucketSize);w.valid=true;return w;
    }
private:
    std::vector<std::array<float,laneCount>> raw;std::vector<ScopeRange> buckets;
    size_t rawCount=0,bucketCount=0;uint64_t firstRaw=0,firstBucket=0,lastBucket=0;
    ScopeFrame lastFrame;bool hasLast=false;
};
}
