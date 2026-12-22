#include "PluginEditor.h"

// Renders the editor to a PNG with demo audio: ToneDrawSnapshot out.png
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    ToneDrawProcessor proc;
    proc.prepareToPlay (48000, 512);
    juce::Random rnd (7);
    juce::AudioBuffer<float> b (2, 512);
    juce::MidiBuffer midi;
    for (int n = 0; n < 48000 * 8; )
    {
        for (int i = 0; i < 512; ++i, ++n)
        {
            const float env = 0.15f + 0.45f * std::abs (std::sin ((float) n / 9000.0f));
            const float v = env * (rnd.nextFloat() * 2 - 1);
            b.setSample (0, i, v); b.setSample (1, i, v);
        }
        // feed the capture through the engine with a running transport
        float l[512], r[512];
        std::copy_n (b.getReadPointer (0), 512, l); std::copy_n (b.getReadPointer (1), 512, r);
        proc.engine.process (l, r, 512, { true, true, n - 512, 120.0, 4 }, {});
    }
    auto& rm = proc.engine.regionManager();
    rm.create (td::EffectType::Throw, 0.0, 1.9);
    rm.create (td::EffectType::Stutter, 4.1, 5.2);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setSize (1655, 950);
    const auto image = ed->createComponentSnapshot (ed->getLocalBounds());
    juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "ui.png");
    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat().writeImageToStream (image, stream);
}
