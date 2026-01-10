#pragma once
#include <vector>

class PitchShifter
{
public:
  // 呼び出し側の LeadMonster.cpp に合わせ、引数を2つに修正
  PitchShifter(int fftSize = 1024, int hopSize = 256);
  ~PitchShifter();

  void Reset(double sampleRate);
  float ProcessSample(float input, float pitchSemitones, int ch);

private:
  float GetInterpolatedSample(float pos, int ch);

  int mBufferSize;
  double mSampleRate;

  struct ChannelData
  {
    std::vector<float> buffer;
    int writePos;
    double readPos;
  };

  ChannelData mChData[2];
};