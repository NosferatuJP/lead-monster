#pragma once

#include "IPlug_include_in_plug_hdr.h"
#include "PitchShifter.h"
#include "Distortion.h" // 追加
#include <memory>
#include <vector>

const int kNumPresets = 1;

enum EParams
{
  kGain = 0,
  kPitch,
  kMix,
  kMaster,
  kDistBypass,
  kNumParams
};

using namespace iplug;
using namespace igraphics;

class LeadMonster final : public Plugin
{
public:
  LeadMonster(const InstanceInfo& info);
  ~LeadMonster();

#if IPLUG_DSP
  void OnReset() override;
  void OnActivate(bool active) override;
  void ProcessBlock(sample** inputs, sample** outputs, int nFrames) override;
  
  std::unique_ptr<PitchShifter> mPitchShifter;
  std::unique_ptr<Distortion> mDistortion; // 追加

private:
  int mLatency = 0;
  std::vector<float> mDryBuffer[2];
  int mDryBufferWritePos = 0;
  int mDryBufferSize = 0;
  int mDryBufferMask = 0;
#endif
};