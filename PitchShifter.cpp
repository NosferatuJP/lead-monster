#include "PitchShifter.h"
#include <algorithm>
#include <cmath>

// コンストラクタ: 引数を2つ受け取り、ビルドエラーを解消
PitchShifter::PitchShifter(int fftSize, int hopSize)
{
  // fftSize をベースに十分なバッファサイズ（例: 4096以上）を確保
  mBufferSize = (fftSize < 4096) ? 4096 : fftSize;

  for (int ch = 0; ch < 2; ch++)
  {
    mChData[ch].buffer.assign(mBufferSize, 0.0f);
    mChData[ch].writePos = 0;
    mChData[ch].readPos = 0.0;
  }
}

PitchShifter::~PitchShifter() {}

void PitchShifter::Reset(double sampleRate)
{
  mSampleRate = sampleRate;
  for (int ch = 0; ch < 2; ch++)
  {
    std::fill(mChData[ch].buffer.begin(), mChData[ch].buffer.end(), 0.0f);
    mChData[ch].writePos = 0;
    mChData[ch].readPos = 0.0;
  }
}

float PitchShifter::ProcessSample(float input, float pitchSemitones, int ch)
{
  ChannelData& cd = mChData[ch];

  // 半音から倍率へ変換
  float ratio = powf(2.0f, pitchSemitones / 12.0f);

  // 書き込み
  cd.buffer[cd.writePos] = input;

  // 2つの読み取り位置（180度位相差）
  float readPos1 = (float)cd.readPos;
  float readPos2 = fmodf((float)cd.readPos + (mBufferSize * 0.5f), (float)mBufferSize);

  // 線形補間
  float out1 = GetInterpolatedSample(readPos1, ch);
  float out2 = GetInterpolatedSample(readPos2, ch);

  // クロスフェード重み（書き込み位置との距離で計算）
  float dist = fmodf(readPos1 - cd.writePos + mBufferSize, (float)mBufferSize);
  float weight = dist / (float)mBufferSize;

  // ミックス
  float output = (out1 * weight) + (out2 * (1.0f - weight));

  // ポインタ更新
  cd.writePos = (cd.writePos + 1) % mBufferSize;
  cd.readPos = fmod(cd.readPos + ratio, (double)mBufferSize);

  return output;
}

float PitchShifter::GetInterpolatedSample(float pos, int ch)
{
  int i0 = (int)pos;
  int i1 = (i0 + 1) % mBufferSize;
  float frac = pos - (float)i0;

  return (1.0f - frac) * mChData[ch].buffer[i0] + frac * mChData[ch].buffer[i1];
}