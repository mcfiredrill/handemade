#include <SDL.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/mman.h>
#include <x86intrin.h>

#include <math.h>

#define Pi32 3.14159265358979f

#define internal static
#define local_persist static
#define global_variable static

typedef int8_t int8;
typedef int16_t int16;
typedef int32_t int32;
typedef int64_t int64;

typedef uint8_t uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef uint64_t uint64;

typedef float real32;
typedef double real64;

#define MAX_CONTROLLERS 4

SDL_GameController *ControllerHandles[MAX_CONTROLLERS];

typedef struct sdl_window_dimension {
  int Width;
  int Height;
} sdl_window_dimension;

typedef struct sdl_offscreen_buffer {
  SDL_Texture *Texture;
  void *Pixels;
  int Width;
  int Height;
  int Pitch;
} sdl_offscreen_buffer;

global_variable sdl_offscreen_buffer GlobalBackbuffer;

sdl_window_dimension SDLGetWindowDimension(SDL_Window *Window) {
  sdl_window_dimension Result;

  SDL_GetWindowSize(Window, &Result.Width, &Result.Height);

  return Result;
}

typedef struct sdl_sound_output {
  int SamplesPerSecond;
  int ToneHz;
  int16 ToneVolume;
  uint32 RunningSampleIndex;
  int WavePeriod;
  int BytesPerSample;
  int SecondaryBufferSize;
  int LatencySampleCount;
  real32 tSine;
} sdl_sound_output;

internal void
SDLFillSoundBuffer(sdl_sound_output *SoundOutput, int ByteToLock, int BytesToWrite) {
  int SampleCount = BytesToWrite / SoundOutput->BytesPerSample;
  void *SoundBuffer = malloc(BytesToWrite);
  int16 *SampleOut = (int16 *)SoundBuffer;
  for(int SampleIndex = 0; SampleIndex < SampleCount; ++SampleIndex) {
    real32 SineValue = sinf(SoundOutput->tSine);
    int16 SampleValue = (int16)(SineValue * SoundOutput->ToneVolume);
    //int16 SampleValue = ((RunningSampleIndex++ / HalfSquareWavePeriod) % 2) ? ToneVolume : - ToneVolume;
    *SampleOut++ = SampleValue;
    *SampleOut++ = SampleValue;

    SoundOutput->tSine += 2.0f*Pi32*1.0f / (real32)SoundOutput->WavePeriod;
    ++SoundOutput->RunningSampleIndex;
  }
  SDL_QueueAudio(1, SoundBuffer, BytesToWrite);
  free(SoundBuffer);
}

internal void
RenderWeirdGradient(sdl_offscreen_buffer Buffer, int x_offset, int y_offset) {
  uint8 *Row = (uint8 *) Buffer.Pixels;
  for (int y = 0; y < Buffer.Height; ++y) {
    uint8 *Pixel = (uint8 *)Row;
    for (int x = 0; x < Buffer.Width; ++x) {
      *Pixel = (uint8)x + x_offset;
      ++Pixel;
      *Pixel = 0;
      ++Pixel;
      *Pixel = (uint8)y + y_offset;
      ++Pixel;
      *Pixel = 0;
      ++Pixel;
    }
    Row += Buffer.Pitch;
  }
}
//
internal void
SDLResizeTexture(sdl_offscreen_buffer *Buffer, SDL_Renderer *Renderer, int Width, int Height) {
  int BytesPerPixel = 4;
  if (Buffer->Pixels) {
    // free(Pixels);
    munmap(Buffer->Pixels, Buffer->Width * Buffer->Height * BytesPerPixel);
  }
  if (Buffer->Texture) {
    SDL_DestroyTexture(Buffer->Texture);
  }
  Buffer->Texture = SDL_CreateTexture(Renderer,
      SDL_PIXELFORMAT_ARGB8888,
      SDL_TEXTUREACCESS_STREAMING,
      Width,
      Height);
  Buffer->Width = Width;
  Buffer->Height = Height;
  Buffer->Pitch = Width * BytesPerPixel;
  // Pixels = malloc(Width * Height * 4);
  int BitmapMemorySize = (Buffer->Width * Buffer->Height) * BytesPerPixel;
  Buffer->Pixels = mmap(0,
      BitmapMemorySize,
      PROT_READ | PROT_WRITE,
      MAP_ANONYMOUS | MAP_PRIVATE,
      -1,
      0);
}

internal void
SDLUpdateWindow(SDL_Window *Window, SDL_Renderer *Renderer, sdl_offscreen_buffer Buffer) {
  SDL_UpdateTexture(Buffer.Texture,
      0,
      Buffer.Pixels,
      Buffer.Pitch);

  SDL_RenderCopy(Renderer,
      Buffer.Texture,
      0,
      0);

  SDL_RenderPresent(Renderer);
}

bool HandleEvent(SDL_Event *Event) {
  bool ShouldQuit = false;

  switch(Event->type)
  {
    case SDL_QUIT:
      {
        printf("SDL_QUIT\n");
        ShouldQuit = true;
      } break;

    case SDL_WINDOWEVENT:
      {
        switch(Event->window.event)
        {
          case SDL_WINDOWEVENT_RESIZED:
            {
              SDL_Window *Window = SDL_GetWindowFromID(Event->window.windowID);
              SDL_Renderer * Renderer = SDL_GetRenderer(Window);
              printf("SDL_WINDOWEVENT_RESIZED (%d, %d)\n", Event->window.data1, Event->window.data2);
              SDLResizeTexture(&GlobalBackbuffer, Renderer, Event->window.data1, Event->window.data2);
            } break;

          case SDL_WINDOWEVENT_FOCUS_GAINED:
            {
              printf("SDL_WINDOWEVENT_FOCUS_GAINED\n");
            } break;

          case SDL_WINDOWEVENT_EXPOSED:
            {
              SDL_Window *Window = SDL_GetWindowFromID(Event->window.windowID);
              SDL_Renderer *Renderer = SDL_GetRenderer(Window);
              SDLUpdateWindow(Window, Renderer, GlobalBackbuffer);
            } break;
        }
      } break;
  }

  return(ShouldQuit);
}

internal void SDLOpenGameControllers() {
  int MaxJoysticks = SDL_NumJoysticks();
  int ControllerIndex = 0;
  for(int JoystickIndex = 0; JoystickIndex < MaxJoysticks; JoystickIndex++) {
    if(!SDL_IsGameController(JoystickIndex)) {
      printf("not a game controller: %i\n", JoystickIndex);
      continue;
    }
    if(ControllerIndex >= MAX_CONTROLLERS) {
      break;
    }
    ControllerHandles[ControllerIndex] = SDL_GameControllerOpen(JoystickIndex);
    printf("opened controller: %i\n", JoystickIndex);
    ControllerIndex++;
  }
}

internal void SDLAudioCallback(void *UserData, Uint8 *AudioData, int Length) {
  // Clear our audio buffer to silence.
  memset(AudioData, 0, Length);
}

internal void SDLInitAudio(int32 SamplesPerSecond, int32 BufferSize) {
  SDL_AudioSpec AudioSettings = {0};

  AudioSettings.freq = SamplesPerSecond;
  AudioSettings.format = AUDIO_S16LSB;
  AudioSettings.channels = 2;
  AudioSettings.samples = BufferSize;
  // AudioSettings.callback = &SDLAudioCallback;

  SDL_OpenAudio(&AudioSettings, 0);

  printf("Initialised an Audio device at frequency %d Hz, %d Channels\n",
      AudioSettings.freq, AudioSettings.channels);

  if(AudioSettings.format != AUDIO_S16LSB) {
    printf("Oops! We didn't get AUDIO_S16LSB as our sample format!\n");
    SDL_CloseAudio();
  }

  SDL_PauseAudio(0);
}

int main(int argc, char *argv[]) {
  SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_AUDIO);
  uint64 PerfCountFrequency = SDL_GetPerformanceFrequency();

  // init our controllers
  SDLOpenGameControllers();

  // Create our window.
  SDL_Window *Window = SDL_CreateWindow("hands made",
      SDL_WINDOWPOS_UNDEFINED,
      SDL_WINDOWPOS_UNDEFINED,
      640,
      480,
      SDL_WINDOW_RESIZABLE);

  if(Window) {
    // Create a "Renderer" for our window.
    SDL_Renderer *Renderer = SDL_CreateRenderer(Window,
        -1,
        0);
    if (Renderer) {
      bool Running = true;
      sdl_window_dimension Dimension = SDLGetWindowDimension(Window);
      SDLResizeTexture(&GlobalBackbuffer, Renderer, Dimension.Width, Dimension.Height);

      int x_offset, y_offset;

      sdl_sound_output SoundOutput = {};
      SoundOutput.SamplesPerSecond = 48000;
      SoundOutput.ToneHz = 256;
      SoundOutput.ToneVolume = 3000;
      SoundOutput.WavePeriod = SoundOutput.SamplesPerSecond / SoundOutput.ToneHz;
      SoundOutput.BytesPerSample = sizeof(int16) * 2;
      SoundOutput.LatencySampleCount = SoundOutput.SamplesPerSecond / 15;

      // open audio device
      SDLInitAudio(SoundOutput.SamplesPerSecond, SoundOutput.SamplesPerSecond * SoundOutput.BytesPerSample / 60);
      SDLFillSoundBuffer(&SoundOutput, 0, SoundOutput.LatencySampleCount*SoundOutput.BytesPerSample);
      SDL_PauseAudio(0);

      uint64 LastCounter = SDL_GetPerformanceCounter();
      uint64 LastCycleCount = _rdtsc();
      while(Running) {
        SDL_Event Event;
        while(SDL_PollEvent(&Event)) {
          if (HandleEvent(&Event)) {
            Running = false;
          }
        }
        // poll controllers
        for(int ControllerIndex = 0; ControllerIndex < MAX_CONTROLLERS; ControllerIndex++) {
          if(ControllerHandles[ControllerIndex] != 0 && SDL_GameControllerGetAttached(ControllerHandles[ControllerIndex])) {
            bool Up = SDL_GameControllerGetButton(ControllerHandles[ControllerIndex], SDL_CONTROLLER_BUTTON_DPAD_UP);
            bool Down = SDL_GameControllerGetButton(ControllerHandles[ControllerIndex], SDL_CONTROLLER_BUTTON_DPAD_DOWN);
            bool Left = SDL_GameControllerGetButton(ControllerHandles[ControllerIndex], SDL_CONTROLLER_BUTTON_DPAD_LEFT);
            bool Right = SDL_GameControllerGetButton(ControllerHandles[ControllerIndex], SDL_CONTROLLER_BUTTON_DPAD_RIGHT);

            bool Start = SDL_GameControllerGetButton(ControllerHandles[ControllerIndex], SDL_CONTROLLER_BUTTON_START);
            bool Back = SDL_GameControllerGetButton(ControllerHandles[ControllerIndex], SDL_CONTROLLER_BUTTON_BACK);
            bool LeftShoulder = SDL_GameControllerGetButton(ControllerHandles[ControllerIndex], SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
            bool RightShoulder = SDL_GameControllerGetButton(ControllerHandles[ControllerIndex], SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);

            bool AButton = SDL_GameControllerGetButton(ControllerHandles[ControllerIndex], SDL_CONTROLLER_BUTTON_A);
            bool BButton = SDL_GameControllerGetButton(ControllerHandles[ControllerIndex], SDL_CONTROLLER_BUTTON_B);
            bool XButton = SDL_GameControllerGetButton(ControllerHandles[ControllerIndex], SDL_CONTROLLER_BUTTON_X);
            bool YButton = SDL_GameControllerGetButton(ControllerHandles[ControllerIndex], SDL_CONTROLLER_BUTTON_Y);

            int16 StickX = SDL_GameControllerGetAxis(ControllerHandles[ControllerIndex], SDL_CONTROLLER_AXIS_LEFTX);
            int16 StickY = SDL_GameControllerGetAxis(ControllerHandles[ControllerIndex], SDL_CONTROLLER_AXIS_LEFTY);

            x_offset += StickX / 4096;
            y_offset += StickY / 4096;

            SoundOutput.ToneHz = 512 + (int)(256.0f*((real32)StickY / 30000.0f));
            SoundOutput.WavePeriod = SoundOutput.SamplesPerSecond/SoundOutput.ToneHz;
          } else {
            // this controller is not plugged in
          }
        }

        // RenderWeirdGradient(XOffset, YOffset);
        RenderWeirdGradient(GlobalBackbuffer, x_offset++, y_offset);

        // sound output test
        int TargetQueueBytes = SoundOutput.LatencySampleCount * SoundOutput.BytesPerSample;
        int BytesToWrite = TargetQueueBytes - SDL_GetQueuedAudioSize(1);
        SDLFillSoundBuffer(&SoundOutput, 0, BytesToWrite);

        SDLUpdateWindow(Window, Renderer, GlobalBackbuffer);
        uint64 EndCycleCount = _rdtsc();
        uint64 EndCounter = SDL_GetPerformanceCounter();
        uint64 CounterElapsed = EndCounter - LastCounter;
        uint64 CyclesElapsed = EndCycleCount - LastCycleCount;

        real64 MSPerFrame = (((1000.0f * (real64)CounterElapsed) / (real64)PerfCountFrequency));
        real64 FPS = (real64)PerfCountFrequency / (real64)CounterElapsed;
        real64 MCPF = ((real64)CyclesElapsed / (1000.0f * 1000.0f));

        printf("%0.2f ms/f %.02f/s, %.02f/mc/f\n", MSPerFrame, FPS, MCPF);
      }

    } else {
      // TODO(casey): Logging
    }
  } else {
    // TODO(casey): Logging
  }

  SDL_Quit();
  return(0);
}
