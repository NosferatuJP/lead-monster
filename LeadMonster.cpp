#include "LeadMonster.h"
#include "IPlug_include_in_plug_src.h"
#include "IControls.h"
#include <cmath>
#include <memory>

LeadMonster::LeadMonster(const InstanceInfo& info)
: iplug::Plugin(info, MakeConfig(kNumParams, kNumPresets))
{
  mPitchShifter = std::make_unique<PitchShifter>(1024, 256);
  // 最大構成を想定してバッファを事前に確保
  mPitchShifter->Setup(192000.0, 1024);
  // 遅延量を計算してキャッシュし、ホストに報告
  mLatency = mPitchShifter->GetLatencyInSamples();
  SetLatency(mLatency);

  GetParam(kGain)->InitDouble("Gain", 50.0, 0.0, 100.0, 0.01, "%");
  GetParam(kPitch)->InitDouble("Pitch", 0.0, -12.0, 12.0, 0.01, "semitones");
  GetParam(kMix)->InitDouble("Mix", 0.0, 0.0, 100.0, 0.01, "%");
  GetParam(kMaster)->InitDouble("Master", 50.0, 0.0, 100.0, 0.01, "%");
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

LeadMonster::~LeadMonster()
{
  // unique_ptrが自動でメモリを解放するため、何もしない
}

#if IPLUG_DSP

void LeadMonster::OnReset()
{
  mPitchShifter->Setup(GetSampleRate(), GetBlockSize());
  
  const int newLatency = mPitchShifter->GetLatencyInSamples();
  
  if (newLatency != mLatency)
  {
    mLatency = newLatency;
    SetLatency(mLatency);
  }

  // --- Dry Buffer Initialization ---
  if (mLatency > 0)
  {
    // mLatency以上の2のべき乗をサイズとする
    mDryBufferSize = 1;
    while (mDryBufferSize < mLatency) {
      mDryBufferSize *= 2;
    }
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

void LeadMonster::OnActivate(bool active)
{
  if(active)
    OnReset();
}

void LeadMonster::ProcessBlock(sample** inputs, sample** outputs, int nFrames)
{
  // 1. パラメータの取得
  const float mix = (float)GetParam(kMix)->Value() / 100.0f;
  const float pitchKnob = (float)GetParam(kPitch)->Value(); // -12.0 to +12.0
  const float gainValue = (float)GetParam(kGain)->Value();  // 0.0 to 100.0
  const double master = GetParam(kMaster)->Value() / 100.0;
  const bool distBypass = GetParam(kDistBypass)->Bool();
  const int nChans = NOutChansConnected();
  const float denormalSafe = 1e-18f;

  // 2. ピッチ比（ratio）の再計算
  // このShifterの仕様 [Freq_out = Freq_in * (2.0 - ratio)] に合わせるための変換式:
  // 1oct上(x2)   -> pitch=+12 -> targetFactor=2.0 -> ratio = 2.0 - 2.0 = 0.0
  // 変化なし(x1) -> pitch=  0 -> targetFactor=1.0 -> ratio = 2.0 - 1.0 = 1.0
  // 1oct下(x0.5) -> pitch=-12 -> targetFactor=0.5 -> ratio = 2.0 - 0.5 = 1.5
  
  float targetFactor = powf(2.0f, pitchKnob / 12.0f);
  float ratio = 2.0f - targetFactor;
  
  // 範囲を厳格に制限 (ratio 0.0〜1.5 の間が ±1オクターブに相当)
  ratio = std::max(0.0f, std::min(ratio, 1.5f));

  // 3. ディストーション用ドライブ係数 (0〜100 を 1〜11倍にスケーリング)
  const float drive = 1.0f + (gainValue * 0.1f);

  for (int s = 0; s < nFrames; s++)
  {
    if (mDryBufferSize > 0)
    {
      for (int c = 0; c < nChans; c++) {
        mDryBuffer[c][mDryBufferWritePos] = (float)inputs[c][s];
      }
    }

    for (int c = 0; c < nChans; c++)
    {
      // --- ステージ1: ドライ信号（遅延補正済）の取得 ---
      float delayedDry;
      if (mDryBufferSize > 0)
      {
        const int readPos = (mDryBufferWritePos - mLatency + mDryBufferSize) & mDryBufferMask;
        delayedDry = mDryBuffer[c][readPos] + denormalSafe;
      }
      else
      {
        delayedDry = (float)inputs[c][s] + denormalSafe;
      }

      // --- ステージ2: ピッチシフト処理 ---
      float wetSignal;
      if (std::abs(pitchKnob) < 0.01f)
      {
        wetSignal = delayedDry; 
      }
      else
      {
        wetSignal = mPitchShifter->ProcessSample((float)inputs[c][s] + denormalSafe, ratio, c);
      }

      // --- ステージ3: Mix（仕様：ディストーションの前段階） ---
      float mixedSignal = (delayedDry * (1.0f - mix)) + (wetSignal * mix);

      // --- ステージ4: Distortion（Mix結果に対して適用） ---
      float finalSignal = mixedSignal;
      if (!distBypass)
      {
        // 1. ゲインをかけて歪ませる
        finalSignal = std::tanh(mixedSignal * drive);
        
        // 2. 音量の低下を補正（メイクアップゲイン）
        finalSignal *= (1.0f + (gainValue * 0.005f));
      }

      // --- ステージ5: Master & Output ---
      outputs[c][s] = (sample)(finalSignal * master);
    }

    if (mDryBufferSize > 0)
    {
      mDryBufferWritePos = (mDryBufferWritePos + 1) & mDryBufferMask;
    }
  }
}

#endif
