#pragma once
#include <vector>

class PitchShifter
{
public:
  PitchShifter(int fftSize = 1024, int hopSize = 256);
  ~PitchShifter();

  void Setup(double sampleRate, int blockSize);
  void Reset();
  float GetLatencyInSamples() const;

  float ProcessSample(float input, float ratio, int ch);

private:
  int mBufferSize;
  int mBufferMask;
  double mSampleRate;
  int mBlockSize;

  float mWindowSize;
  float mInvWindowSize;

  struct ChannelData
  {
    std::vector<float> buffer;
    int writePos;
    double readPos;
  };

  ChannelData mChData[2];
};