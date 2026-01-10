#include "PitchShifter.h"
#include <algorithm>
#include <cmath>

PitchShifter::PitchShifter(int fftSize, int hopSize)
: mBufferSize(32768) // 固定の巨大なバッファを確保
, mBufferMask(mBufferSize - 1)
, mSampleRate(0.0)
, mBlockSize(0)
, mWindowSize(0.0f)
, mInvWindowSize(0.0f)
{
  for (int ch = 0; ch < 2; ch++)
  {
    mChData[ch].buffer.resize(mBufferSize, 0.0f); //ここで一度だけ確保
    mChData[ch].writePos = 0;
    mChData[ch].readPos = 0.0;
  }
}

PitchShifter::~PitchShifter() {}

void PitchShifter::Setup(double sampleRate, int blockSize)
{
  // このメソッドではメモリ確保を絶対に行わない
  mSampleRate = (sampleRate > 100.0) ? sampleRate : 44100.0;
  mBlockSize = (blockSize > 0) ? blockSize : 512;

  // サンプルレートに依存する値は常に再計算
  mWindowSize = (float)mSampleRate * 0.050f;
  mInvWindowSize = (mWindowSize > 0.0001f) ? (1.0f / mWindowSize) : 0.0f;

  Reset();
}

void PitchShifter::Reset()
{
  // バッファの中身とポインタをクリアするだけ
  for (int ch = 0; ch < 2; ch++)
  {
    if(!mChData[ch].buffer.empty())
      std::fill(mChData[ch].buffer.begin(), mChData[ch].buffer.end(), 0.0f);
    
    mChData[ch].writePos = 0;
    mChData[ch].readPos = 0.0;
  }
}

float PitchShifter::ProcessSample(float input, float ratio, int ch)
{
  ChannelData& cd = mChData[ch];

  // 1. 書き込み
  cd.buffer[cd.writePos] = input;

  // 2. 位相と読み取り位置
  const float p1 = (float)cd.readPos;
  float p2 = p1 + 0.5f;
  if (p2 >= 1.0f)
    p2 -= 1.0f;

  // 3. 読み取りロジックのPDC同期
  auto getSampleSafe = [&](float phase) {
    const float displacement = phase * mWindowSize;
    // 基準遅延(mWindowSize)を差し引き、ピッチによる変位(displacement)を加える
    const float read_pos_unwrapped = (float)(cd.writePos + mBufferSize) - mWindowSize + displacement;

    const float floor_pos = std::floor(read_pos_unwrapped);
    const int i0 = static_cast<int>(floor_pos);
    const float frac = read_pos_unwrapped - floor_pos;

    const int i1 = i0 + 1;
    
    return (1.0f - frac) * cd.buffer[i0 & mBufferMask] + frac * cd.buffer[i1 & mBufferMask];
  };

  const float out1 = getSampleSafe(p1);
  const float out2 = getSampleSafe(p2);

  // 4. クロスフェード
  const float weight = (p1 <= 0.5f) ? (p1 * 2.0f) : (2.0f - (p1 * 2.0f));
  const float output = (out1 * weight) + (out2 * (1.0f - weight));

  // 5. 更新処理
  cd.writePos = (cd.writePos + 1) & mBufferMask;
  cd.readPos += (1.0f - ratio) * mInvWindowSize;

  // 位相のラッピング
  if (cd.readPos >= 1.0)
    cd.readPos -= 1.0;
  if (cd.readPos < 0.0)
    cd.readPos += 1.0;

  return output;
}

float PitchShifter::GetLatencyInSamples() const
{
  // アルゴリズムの最大遅延はウィンドウサイズに相当する
  return std::ceil(mWindowSize);
}