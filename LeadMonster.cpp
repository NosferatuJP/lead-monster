#include "LeadMonster.h"
#include "IPlug_include_in_plug_src.h"
#include "IControls.h"
#include <cmath>

LeadMonster::LeadMonster(const InstanceInfo& info)
: iplug::Plugin(info, MakeConfig(kNumParams, kNumPresets))
{
  GetParam(kGain)->InitDouble("Gain", 50.0, 0.0, 100.0, 0.01, "%");
  GetParam(kMaster)->InitDouble("Master", 50.0, 0.0, 100.0, 0.01, "%");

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

    // Style for the knobs
    IVStyle knobStyle = DEFAULT_STYLE;
    knobStyle.labelText = IText(24.f, COLOR_BLACK, "Roboto-Regular", EAlign::Center, EVAlign::Top);
    knobStyle.valueText = IText(18.f, COLOR_BLACK, "Roboto-Regular", EAlign::Center, EVAlign::Bottom);

    // Area for knobs
    IRECT knobsArea = bounds.GetReducedFromTop(80).GetPadded(-20);
    IRECT gainArea = knobsArea.GetFromTop(knobsArea.H() / 2);
    IRECT masterArea = knobsArea.GetFromBottom(knobsArea.H() / 2);

    // Gain
    pGraphics->AttachControl(new IVKnobControl(gainArea.GetCentredInside(120), kGain, "Gain", knobStyle));
    
    // Master
    pGraphics->AttachControl(new IVKnobControl(masterArea.GetCentredInside(120), kMaster, "Master", knobStyle));
  };
#endif
}

#if IPLUG_DSP
void LeadMonster::ProcessBlock(sample** inputs, sample** outputs, int nFrames)
{
  const double gain = GetParam(kGain)->Value();
  const double drive = 1. + (gain * gain) / 100.; // Quadratic gain curve for more aggressive distortion
  const double master = GetParam(kMaster)->Value() / 100.;
  const int nChans = NOutChansConnected();
  
  for (int s = 0; s < nFrames; s++) {
    for (int c = 0; c < nChans; c++) {
      sample inputSample = inputs[c][s];
      sample amplified = inputSample * drive;
      sample clipped = std::tanh(amplified);
      outputs[c][s] = clipped * master;
    }
  }
}
#endif
