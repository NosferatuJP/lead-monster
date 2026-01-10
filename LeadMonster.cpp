#include "LeadMonster.h"
#include "IPlug_include_in_plug_src.h"
#include "IControls.h"
#include <cmath>

LeadMonster::LeadMonster(const InstanceInfo& info)

: iplug::Plugin(info, MakeConfig(kNumParams, kNumPresets))

#if IPLUG_DSP

, mPitchShifter(1024, 256) // Initialize PitchShifter with FFT size and hop size

#endif

{

  GetParam(kGain)->InitDouble("Gain", 50.0, 0.0, 100.0, 0.01, "%");

  GetParam(kPitch)->InitDouble("Pitch", 0.0, -12.0, 12.0, 0.01, "semitones");

  GetParam(kMix)->InitDouble("Mix", 0.0, 0.0, 100.0, 0.01, "%");

  GetParam(kMaster)->InitDouble("Master", 50.0, 0.0, 100.0, 0.01, "%");

  GetParam(kDistBypass)->InitBool("Dist Bypass", false); // ディストーションバイパスパラメータを初期化



#if IPLUG_EDITOR // http://bit.ly/2S64BDd

  mMakeGraphicsFunc = [&]() {

    return MakeGraphics(*this, PLUG_WIDTH, PLUG_HEIGHT, PLUG_FPS, GetScaleForScreen(PLUG_WIDTH, PLUG_HEIGHT));

  };

  

  mLayoutFunc = [&](IGraphics* pGraphics) {

    pGraphics->AttachCornerResizer(EUIResizerMode::Scale, false);

    pGraphics->AttachPanelBackground(COLOR_YELLOW);

    pGraphics->LoadFont("Roboto-Regular", ROBOTO_FN);

    const IRECT bounds = pGraphics->GetBounds();



    // Header

    pGraphics->AttachControl(new ITextControl(bounds.GetFromTop(80), "LEAD MONSTER", IText(50, COLOR_BLACK, "Roboto-Regular", EAlign::Center)));



    IRECT knobsArea = bounds.GetReducedFromTop(80).GetPadded(-20);

    auto nextKnob = [&, n = 0]() mutable {

      return knobsArea.GetGridCell(n++, 2, 2).GetCentredInside(120);

    };



    // Style for the knobs

    IVStyle knobStyle = DEFAULT_STYLE;

    knobStyle.labelText = IText(24.f, COLOR_BLACK, "Roboto-Regular", EAlign::Center, EVAlign::Top);

    knobStyle.valueText = IText(18.f, COLOR_BLACK, "Roboto-Regular", EAlign::Center, EVAlign::Bottom);



    // Knobs

    pGraphics->AttachControl(new IVKnobControl(nextKnob(), kGain, "Gain", knobStyle));

    pGraphics->AttachControl(new IVKnobControl(nextKnob(), kPitch, "Pitch", knobStyle));

    pGraphics->AttachControl(new IVKnobControl(nextKnob(), kMix, "Mix", knobStyle));

    pGraphics->AttachControl(new IVKnobControl(nextKnob(), kMaster, "Master", knobStyle));

    

            // ディストーションバイパスチェックボックスを追加

    

            IRECT bypassRect = bounds.GetFromBottom(60).GetCentredInside(150, 30);

    

        

    

                        pGraphics->AttachControl(new ITextToggleControl(bypassRect, kDistBypass, "Active", "Bypassed", DEFAULT_TEXT));

  };

#endif

}



#if IPLUG_DSP

void LeadMonster::OnReset()
{
  mResetting = true;
  mPitchShifter.Reset(GetSampleRate());
  SetLatency(0);
  mResetting = false;
}

void LeadMonster::ProcessBlock(sample** inputs, sample** outputs, int nFrames)
{
  // リセット中はオーディオ処理をスキップ
  if (mResetting) {
    return;
  }

  const float mix = (float)GetParam(kMix)->Value() / 100.f;
  const float pitch = (float)GetParam(kPitch)->Value();
  const float ratio = powf(2.0f, pitch / 12.0f);
  const double master = GetParam(kMaster)->Value() / 100.0;
  const bool distBypass = GetParam(kDistBypass)->Bool();
  const int nChans = NOutChansConnected();

  for (int s = 0; s < nFrames; s++)
  {
    for (int c = 0; c < nChans; c++)
    {
      float drySignal = (float)inputs[c][s] + 1e-18f;

      // 【負荷対策】Mixが0でピッチ変更もないなら、処理を完全に飛ばす
      if (mix <= 0.001f && pitch == 0.0f)
      {
        outputs[c][s] = inputs[c][s] * (sample)master;
        continue;
      }

      // 1. ピッチシフト
      float wetSignal = mPitchShifter.ProcessSample(drySignal, ratio, c);

      // 2. ミックス
      float mixedSignal = (1.f - mix) * drySignal + mix * wetSignal;

      // 3. ディストーション
      float finalSignal = mixedSignal;
      if (!distBypass)
      {
        // tanhは非常に重いので、ここも必要最小限に
        finalSignal = std::tanh(mixedSignal * (float)(1. + (GetParam(kGain)->Value() * 0.5)));
      }

      outputs[c][s] = (sample)finalSignal * (sample)master;
    }
  }
}

// LeadMonster.cpp に追加

void LeadMonster::OnActivate(bool active)
{
  mResetting = true;
  if (active)
  {
    mPitchShifter.Reset(GetSampleRate()); // 有効化された時にバッファをクリア
  }
  mResetting = false;
}

#endif
