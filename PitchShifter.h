#pragma once
#include <vector>

class PitchShifter
{
public:
  PitchShifter(int fftSize = 1024, int hopSize = 256);
  ~PitchShifter();

  void Reset(double sampleRate);
  // pitchSemitones ではなく比率（ratio）を直接受け取るように変更
  float ProcessSample(float input, float ratio, int ch);

private:
  float GetInterpolatedSample(float pos, int ch);

  int mBufferSize;
  int mBufferMask; // 高速化のためのマスク
  double mSampleRate;

  struct ChannelData
  {
    std::vector<float> buffer;
    int writePos;
    double readPos;
  };

  ChannelData mChData[2];
};