#include "PitchShifter.h"
#include <algorithm>
#include <cmath>

PitchShifter::PitchShifter(int fftSize, int hopSize)
{
  // 2のべき乗（16384）に固定し、ビット演算を有効にする
  mBufferSize = 16384;
  mBufferMask = mBufferSize - 1;
  mSampleRate = 44100.0;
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
  mSampleRate = (sampleRate > 100.0) ? sampleRate : 44100.0;
  for (int ch = 0; ch < 2; ch++)
  {
    std::fill(mChData[ch].buffer.begin(), mChData[ch].buffer.end(), 0.0f);
    mChData[ch].writePos = 0;
    mChData[ch].readPos = 0.0;
  }
}

// 毎サンプル呼ばれる関数を極限まで軽量化
float PitchShifter::ProcessSample(float input, float ratio, int ch)
{
  ChannelData& cd = mChData[ch];

  // 1. 定数計算（本来はResetなどで計算すべきだが、まずはここを整理）
  const float windowSize = (float)mSampleRate * 0.050f;
  const float invWindowSize = 1.0f / windowSize;

  // 2. 書き込み（マスク処理で高速化）
  cd.buffer[cd.writePos] = input;

  // 3. 位相と読み取り位置
  float p1 = (float)cd.readPos;
  float p2 = p1 + 0.5f;
  if (p2 >= 1.0f)
    p2 -= 1.0f;

  // 読み取り位置の計算（ビット演算を活用）
  auto getSampleFast = [&](float phase) {
    float offset = phase * windowSize;
    float pos = (float)cd.writePos - offset;

    // 高速なインデックスラッピング
    int i0 = (int)pos;
    while (i0 < 0)
      i0 += mBufferSize;
    int i1 = (i0 + 1) & mBufferMask;
    float frac = pos - (float)((int)pos);

    i0 &= mBufferMask;
    return (1.0f - frac) * cd.buffer[i0] + frac * cd.buffer[i1];
  };

  float out1 = getSampleFast(p1);
  float out2 = getSampleFast(p2);

  // 4. ★軽量化の核心：cosfを使わず、直線的な重み付けを採用
  // これだけでCPU負荷が劇的に下がります
  float weight = (p1 <= 0.5f) ? (p1 * 2.0f) : (2.0f - (p1 * 2.0f));

  float output = (out1 * weight) + (out2 * (1.0f - weight));

  // 5. 更新処理
  cd.writePos = (cd.writePos + 1) & mBufferMask;
  cd.readPos += (1.0f - ratio) * invWindowSize;

  // 位相のラッピング（1.0を超えたら戻す）
  if (cd.readPos >= 1.0)
    cd.readPos -= 1.0;
  if (cd.readPos < 0.0)
    cd.readPos += 1.0;

  return output;
}