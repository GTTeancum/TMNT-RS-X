/* SDL dummy-device calibration, not game content or playable code. */
#include "film.h"
#include <SDL.h>
#include <assert.h>
#include <math.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static atomic_bool pulse;
static void SDLCALL callback(void *unused,Uint8 *dst,int len){
 (void)unused;static unsigned n;
 int16_t *b=(int16_t*)dst;
 bool lit=atomic_load_explicit(&pulse,memory_order_relaxed);
 for(int i=0;i<len/4;i++){
    int16_t q=lit?(int16_t)(8700*sin(6.283185307179586*960*n/48000)):0;
    b[2*i]=q;b[2*i+1]=q;n++;
 }
 tmfilmAudio(dst,(size_t)len);
}
int main(void){
 assert(tmfilmInit());
 assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_TIMER)==0);
 SDL_Window*w=SDL_CreateWindow("Synthetic AV control",0,0,400,240,SDL_WINDOW_SHOWN);assert(w);
 SDL_Renderer*r=SDL_CreateRenderer(w,-1,SDL_RENDERER_SOFTWARE);assert(r);
 SDL_Texture*t=SDL_CreateTexture(r,SDL_PIXELFORMAT_ABGR8888,SDL_TEXTUREACCESS_STREAMING,400,240);assert(t);
 SDL_AudioSpec wanted={0},got={0};wanted.freq=48000;wanted.format=AUDIO_S16SYS;
 wanted.channels=2;wanted.samples=1024;wanted.callback=callback;
 SDL_AudioDeviceID dev=SDL_OpenAudioDevice(NULL,0,&wanted,&got,0);assert(dev);
 tmfilmAudioFormat(got.freq,got.channels,got.format,got.samples);SDL_PauseAudioDevice(dev,0);
 static uint32_t fb[400*240];
 const uint32_t start=SDL_GetTicks();bool held=false,resumed=false;unsigned f=0;
 for(;;){
  unsigned ms=SDL_GetTicks()-start;
  if(ms>3700)break;
  if(ms>=1240&&ms<1720){if(!held){held=true;tmfilmHold(true);}SDL_Delay(10);continue;}
  if(held&&!resumed){resumed=true;tmfilmHold(false);}
  bool lit=(ms>=590&&ms<875)||(ms>=2440&&ms<2740);
  for(unsigned x=0;x<400*240;x++)fb[x]=lit?0xff3232f0u:0xff0c0c0cu;
  assert(SDL_UpdateTexture(t,NULL,fb,1600)==0&&SDL_RenderClear(r)==0&&SDL_RenderCopy(r,t,NULL,NULL)==0);
  SDL_RenderPresent(r);atomic_store_explicit(&pulse,lit,memory_order_release);
  tmfilmVideo(fb,400,240,400);if(!(f++%22))tmfilmContext(10,0,-1,0,0,0,0,f,f);
  SDL_Delay(11);
 }
 SDL_CloseAudioDevice(dev);tmfilmStop();
 SDL_DestroyTexture(t);SDL_DestroyRenderer(r);SDL_DestroyWindow(w);SDL_Quit();
 return 0;
}
