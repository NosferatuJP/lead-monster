#include "LeadMonster.h"
#include "IPlug_include_in_plug_src.h"
#include "IControls.h"
#include <cmath>

LeadMonster::LeadMonster(const InstanceInfo& info)
: iplug::Plugin(info, MakeConfig(kNumParams, kNumPresets))
{
  mPitchShifter = std::make_unique<PitchShifter>(1024, 256);
  mDistortion = std::make_unique<Distortion>();
  
  // 初期設定
  mPitchShifter->Setup(192000.0, 1024);
  mLatency = mPitchShifter->GetLatencyInSamples();
  SetLatency(mLatency);

  // パラメータ初期化
  GetParam(kGain)->InitDouble("Gain", 0.0, 0.0, 100.0, 0.01, "%");
  GetParam(kPitch)->InitDouble("Pitch", 0.0, -12.0, 12.0, 0.01, "semitones");
  GetParam(kMix)->InitDouble("Mix", 50.0, 0.0, 100.0, 0.01, "%");
  GetParam(kMaster)->InitDouble("Master", 80.0, 0.0, 100.0, 0.01, "%");
  GetParam(kDistBypass)->InitBool("Dist Bypass", false);

#if IPLUG_EDITOR
  mMakeGraphicsFunc = [&]() {
    return MakeGraphics(*this, PLUG_WIDTH, PLUG_HEIGHT, PLUG_FPS, GetScaleForScreen(PLUG_WIDTH, PLUG_HEIGHT));
  };
  
  mLayoutFunc = [&](IGraphics* pGraphics) {
    pGraphics->AttachCornerResizer(EUIResizerMode::Scale, false);
    pGraphics->AttachPanelBackground(COLOR_YELLOW);
    pGraphics->LoadFont("Roboto-Regular", ROBOTO_FN);
    const IRECT bounds = pGraphics->GetBounds();

    pGraphics->AttachControl(new ITextControl(bounds.GetFromTop(80), "LEAD MONSTER", IText(50, COLOR_BLACK, "Roboto-Regular", EAlign::Center)));

    IRECT knobsArea = bounds.GetReducedFromTop(80).GetPadded(-20);
    auto nextKnob = [&, n = 0]() mutable {
      return knobsArea.GetGridCell(n++, 2, 2).GetCentredInside(120);
    };

    IVStyle knobStyle = DEFAULT_STYLE;
    knobStyle.labelText = IText(24.f, COLOR_BLACK, "Roboto-Regular", EAlign::Center, EVAlign::Top);
    knobStyle.valueText = IText(18.f, COLOR_BLACK, "Roboto-Regular", EAlign::Center, EVAlign::Bottom);

    pGraphics->AttachControl(new IVKnobControl(nextKnob(), kGain, "Gain", knobStyle));
    pGraphics->AttachControl(new IVKnobControl(nextKnob(), kPitch, "Pitch", knobStyle));
    pGraphics->AttachControl(new IVKnobControl(nextKnob(), kMix, "Mix", knobStyle));
    pGraphics->AttachControl(new IVKnobControl(nextKnob(), kMaster, "Master", knobStyle));
    
    IRECT bypassRect = bounds.GetFromBottom(60).GetCentredInside(150, 30);
    pGraphics->AttachControl(new ITextToggleControl(bypassRect, kDistBypass, "Active", "Bypassed", DEFAULT_TEXT));
  };
#endif
}

// デストラクタの実装（LNK2001解決用）
LeadMonster::~LeadMonster()
{
  // unique_ptrにより自動解放されます
}

#if IPLUG_DSP

// OnResetの実装（LNK2001解決用）
void LeadMonster::OnReset()
{
  mPitchShifter->Setup(GetSampleRate(), GetBlockSize());
  
  const int newLatency = mPitchShifter->GetLatencyInSamples();
  if (newLatency != mLatency)
  {
    mLatency = newLatency;
    SetLatency(mLatency);
  }

  // ドライ信号用バッファの初期化
  if (mLatency > 0)
  {
    mDryBufferSize = 1;
    while (mDryBufferSize < mLatency) { mDryBufferSize *= 2; }
    mDryBufferMask = mDryBufferSize - 1;
    
    for (int ch = 0; ch < 2; ch++) {
      mDryBuffer[ch].assign(mDryBufferSize, 0.f);
    }
  }
  else
  {
    mDryBufferSize = 0;
    mDryBufferMask = 0;
  }
  mDryBufferWritePos = 0;
}

// OnActivateの実装（LNK2001解決用）
void LeadMonster::OnActivate(bool active)
{
  if(active) OnReset();
}

void LeadMonster::ProcessBlock(sample** inputs, sample** outputs, int nFrames)
{
  const float mix = (float)GetParam(kMix)->Value() / 100.0f;
  const float pitchKnob = (float)GetParam(kPitch)->Value();
  const float gainValue = (float)GetParam(kGain)->Value();
  const double master = GetParam(kMaster)->Value() / 100.0;
  const bool distBypass = GetParam(kDistBypass)->Bool();
  const int nChans = NOutChansConnected();
  const float denormalSafe = 1e-18f;

  // ピッチマッピング計算
  float targetFactor = powf(2.0f, pitchKnob / 12.0f);
  float ratio = 2.0f - targetFactor;
  ratio = std::max(0.0f, std::min(ratio, 1.5f));

  mDistortion->SetDrive(gainValue);

  for (int s = 0; s < nFrames; s++)
  {
    if (mDryBufferSize > 0) {
      for (int c = 0; c < nChans; c++) {
        mDryBuffer[c][mDryBufferWritePos] = (float)inputs[c][s];
      }
    }

    for (int c = 0; c < nChans; c++)
    {
      float delayedDry;
      if (mDryBufferSize > 0) {
        const int readPos = (mDryBufferWritePos - mLatency + mDryBufferSize) & mDryBufferMask;
        delayedDry = mDryBuffer[c][readPos] + denormalSafe;
      } else {
        delayedDry = (float)inputs[c][s] + denormalSafe;
      }

      float wetSignal;
      if (std::abs(pitchKnob) < 0.01f) {
        wetSignal = delayedDry;
      } else {
        wetSignal = mPitchShifter->ProcessSample((float)inputs[c][s] + denormalSafe, ratio, c);
      }

      // Mix -> Distortion
      float mixedSignal = (delayedDry * (1.0f - mix)) + (wetSignal * mix);
      float finalSignal = mixedSignal;
      if (!distBypass) {
        finalSignal = mDistortion->Process(mixedSignal);
      }

      outputs[c][s] = (sample)(finalSignal * master);
    }
    
    if (mDryBufferSize > 0) {
      mDryBufferWritePos = (mDryBufferWritePos + 1) & mDryBufferMask;
    }
  }
}

#endif