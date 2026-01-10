#pragma once

#include "IPlug_include_in_plug_hdr.h"
#include "PitchShifter.h"
#include <atomic>

const int kNumPresets = 1;

enum EParams
{
  kGain = 0,
  kPitch,
  kMix,
  kMaster,
  kDistBypass, // ディストーションバイパスを追加
  kNumParams
};

using namespace iplug;
using namespace igraphics;

class LeadMonster final : public Plugin
{
public:
  LeadMonster(const InstanceInfo& info);

#if IPLUG_DSP // http://bit.ly/2S64BDd
  void OnReset() override;
  void ProcessBlock(sample** inputs, sample** outputs, int nFrames) override;
  void OnActivate(bool active) override;
  PitchShifter mPitchShifter;

private:
  std::atomic<bool> mResetting{false};
#endif
};
