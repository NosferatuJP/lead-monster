#include "PitchShifter.h"
#include <algorithm>
#include <cmath>

#ifndef M_PI
  #define M_PI 3.14159265358979323846
#endif

PitchShifter::PitchShifter(int fftSize, int hopSize)
{
  mBufferSize = 16384; // 十分な余裕を持たせる
  for (int ch = 0; ch < 2; ch++)
  {
    mChData[ch].buffer.assign(mBufferSize, 0.0f);
    mChData[ch].writePos = 0;
    mChData[ch].readPos = 0.0; // 今回は「位相(0.0-1.0)」として管理
  }
}

PitchShifter::~PitchShifter() {}

void PitchShifter::Reset(double sampleRate)
{
  mSampleRate = sampleRate;
  for (int ch = 0; ch < 2; ch++)
  {
    std::fill(mChData[ch].buffer.begin(), mChData[ch].buffer.end(), 0.0f);
  }
}

float PitchShifter::ProcessSample(float input, float pitchSemitones, int ch)
{
  ChannelData& cd = mChData[ch];

  // 1. 基本設定
  float ratio = powf(2.0f, pitchSemitones / 12.0f);

  // 窓の長さ（40ms〜60ms程度がケロケロしにくい）
  float windowSizeInSamples = (float)mSampleRate * 0.050f;

  // 2. 入力を書き込み
  cd.buffer[cd.writePos] = input;

  // 3. 2つのタップ（読み取り位置）の位相を計算
  // 位相 cd.readPos は 0.0 から 1.0 まで動き、一周するとジャンプする
  float phase1 = (float)cd.readPos;
  float phase2 = fmodf(phase1 + 0.5f, 1.0f);

  // 4. 各タップの読み取り位置（書き込み位置からのオフセット）
  float offset1 = phase1 * windowSizeInSamples;
  float offset2 = phase2 * windowSizeInSamples;

  float rPos1 = (float)cd.writePos - offset1;
  if (rPos1 < 0)
    rPos1 += mBufferSize;

  float rPos2 = (float)cd.writePos - offset2;
  if (rPos2 < 0)
    rPos2 += mBufferSize;

  // 5. 線形補間でサンプル取得
  float out1 = GetInterpolatedSample(rPos1, ch);
  float out2 = GetInterpolatedSample(rPos2, ch);

  // 6. クロスフェード重みの計算（サイン窓）
  // phaseが0または1に近づくとき、そのタップを消音してジャンプを隠す
  float weight = 0.5f * (1.0f - cosf(2.0f * (float)M_PI * phase1));

  // 7. ミックス
  float output = (out1 * weight) + (out2 * (1.0f - weight));

  // 8. ポインタと位相の更新
  cd.writePos = (cd.writePos + 1) % mBufferSize;

  // ピッチ比率に応じて位相を進める速度（周波数）を計算
  float phaseIncrement = (1.0f - ratio) / windowSizeInSamples;
  cd.readPos = fmod(cd.readPos + phaseIncrement + 1.0, 1.0); // 常に正の範囲に保つ

  return output;
}

float PitchShifter::GetInterpolatedSample(float pos, int ch)
{
  int i0 = (int)pos;
  int i1 = (i0 + 1) % mBufferSize;
  float frac = pos - (float)i0;
  return (1.0f - frac) * mChData[ch].buffer[i0] + frac * mChData[ch].buffer[i1];
}