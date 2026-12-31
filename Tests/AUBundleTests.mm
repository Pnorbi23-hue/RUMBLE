#include "../Source/BuildVersion.h"
#import <Cocoa/Cocoa.h>
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <vector>
#include <iostream>
#include <cmath>
#include <cstdlib>
static void require(bool value,const char* name){if(!value){std::cerr<<"FAIL "<<name<<'\n';std::exit(1);}}
struct Input {double sampleRate=48000;long position=0;};
static OSStatus input(void* context,AudioUnitRenderActionFlags*,const AudioTimeStamp*,UInt32,UInt32 frames,AudioBufferList* buffers){
 auto& s=*static_cast<Input*>(context);
 for(UInt32 c=0;c<buffers->mNumberBuffers;++c){auto* data=static_cast<float*>(buffers->mBuffers[c].mData);for(UInt32 n=0;n<frames;++n){double t=double(s.position+n)/s.sampleRate;data[n]=float(.7*std::sin(2*M_PI*52*t)*std::exp(-t*8));}}
 s.position+=frames;return noErr;
}
int main(int argc,char**argv){@autoreleasepool{
 require(argc==2,"AU bundle path provided");[NSApplication sharedApplication];
 CFURLRef url=CFURLCreateFromFileSystemRepresentation(nullptr,(const UInt8*)argv[1],strlen(argv[1]),true);
 CFBundleRef bundle=CFBundleCreate(nullptr,url);CFRelease(url);require(bundle&&CFBundleLoadExecutable(bundle),"load actual AU bundle executable");
 require(CFEqual(CFBundleGetValueForInfoDictionaryKey(bundle,CFSTR("CFBundleShortVersionString")),CFSTR(RUMBLE_VERSION)),"AU bundle version matches VERSION");
 auto factory=(AudioComponentFactoryFunction)CFBundleGetFunctionPointerForName(bundle,CFSTR("RUMBLEAUFactory"));require(factory,"exported AU factory");
 AudioComponentDescription desc{'aufx','RmB1','NOLI',0,0};
 auto component=AudioComponentRegister(&desc,CFSTR("NoLimit Plugins: " RUMBLE_DISPLAY_NAME),RUMBLE_VERSION_HEX,factory);require(component,"register AU locally in validation process");
 for(double rate:{44100.,48000.,96000.})for(UInt32 block:{1u,32u,127u,512u,1024u}){
  AudioUnit unit=nullptr;require(AudioComponentInstanceNew(component,&unit)==noErr,"instantiate native AU");
  AudioStreamBasicDescription fmt{};fmt.mSampleRate=rate;fmt.mFormatID=kAudioFormatLinearPCM;fmt.mFormatFlags=kAudioFormatFlagsNativeFloatPacked|kAudioFormatFlagIsNonInterleaved;fmt.mBytesPerPacket=fmt.mBytesPerFrame=4;fmt.mFramesPerPacket=1;fmt.mChannelsPerFrame=2;fmt.mBitsPerChannel=32;
  require(AudioUnitSetProperty(unit,kAudioUnitProperty_StreamFormat,kAudioUnitScope_Input,0,&fmt,sizeof(fmt))==noErr,"set input stream format");
  require(AudioUnitSetProperty(unit,kAudioUnitProperty_StreamFormat,kAudioUnitScope_Output,0,&fmt,sizeof(fmt))==noErr,"set output stream format");
  UInt32 max=1024;AudioUnitSetProperty(unit,kAudioUnitProperty_MaximumFramesPerSlice,kAudioUnitScope_Global,0,&max,sizeof(max));
  Input src;src.sampleRate=rate;AURenderCallbackStruct callback{input,&src};require(AudioUnitSetProperty(unit,kAudioUnitProperty_SetRenderCallback,kAudioUnitScope_Input,0,&callback,sizeof(callback))==noErr,"connect test kick to AU");
  require(AudioUnitInitialize(unit)==noErr,"initialize native AU");Float64 latency=0;UInt32 bytes=sizeof(latency);require(AudioUnitGetProperty(unit,kAudioUnitProperty_Latency,kAudioUnitScope_Global,0,&latency,&bytes)==noErr&&std::abs(latency-16/rate)<1e-8,"native AU latency");
  struct Stereo {UInt32 count;AudioBuffer b[2];} data;std::vector<float> left(block),right(block);data.count=2;data.b[0]={1,block*4,left.data()};data.b[1]={1,block*4,right.data()};
  long total=0;double energy=0;while(total<long(rate*.3)){AudioTimeStamp time{};time.mFlags=kAudioTimeStampSampleTimeValid;time.mSampleTime=total;AudioUnitRenderActionFlags flags=0;require(AudioUnitRender(unit,&flags,&time,0,block,(AudioBufferList*)&data)==noErr,"render native AU block");for(UInt32 n=0;n<block;++n){require(std::isfinite(left[n])&&std::isfinite(right[n]),"finite native AU samples");energy+=left[n]*left[n];}total+=block;}
  require(energy>0,"native AU returns audio");
  CFPropertyListRef state=nullptr;bytes=sizeof(state);require(AudioUnitGetProperty(unit,kAudioUnitProperty_ClassInfo,kAudioUnitScope_Global,0,&state,&bytes)==noErr&&state,"native AU serialize state");require(AudioUnitSetProperty(unit,kAudioUnitProperty_ClassInfo,kAudioUnitScope_Global,0,&state,sizeof(state))==noErr,"native AU restore state");CFRelease(state);
  AudioUnitUninitialize(unit);AudioComponentInstanceDispose(unit);std::cout<<"CONFIGURATION "<<rate<<" Hz / "<<block<<" samples OK\n";
 }
 CFRelease(bundle);std::cout<<"ALL NATIVE AU TESTS PASSED\n";
}}
