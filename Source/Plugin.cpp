#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "Presets.h"

static const char* names[NumP]={"Texture","Drone","Detune","Wind","Shimmer","Motion","Speed","Cutoff","Resonance","Attack","Release","Grit","Echo","Space","Width","Volume"};

static juce::String text(int i,float x) {
    if (i==Texture) return juce::StringArray{"Choir","Glass","Saw Cloud","Dark Bell","Hollow"}[Engine::step(x,5)];
    return juce::String(juce::roundToInt(x*100));
}

struct AbyssPad : juce::AudioProcessor {
    juce::AudioProcessorValueTreeState state; Engine e; std::atomic<float>* raw[NumP]; int program=0;
    static juce::AudioProcessorValueTreeState::ParameterLayout layout() {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        for (int i=0;i<NumP;++i) l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"p"+juce::String(i),1},names[i],
            juce::NormalisableRange<float>(0,1), presets[0].v[i]/100.f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction([i](float x,int){return text(i,x);})));
        return l;
    }
    AbyssPad() : AudioProcessor(BusesProperties().withOutput("Out",juce::AudioChannelSet::stereo(),true)), state(*this,nullptr,"AbyssPad",layout()) {
        for (int i=0;i<NumP;++i) raw[i]=state.getRawParameterValue("p"+juce::String(i));
    }
    void prepareToPlay(double sr,int) override { e.prepare(sr); }
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>& buf,juce::MidiBuffer& midi) override {
        juce::ScopedNoDenormals nd; buf.clear();
        for (int i=0;i<NumP;++i) e.p[i]=raw[i]->load();
        double bpm=145;
        if (auto* ph=getPlayHead()) if (auto pos=ph->getPosition()) {
            if (auto b=pos->getBpm()) bpm=*b;
            if (pos->getIsPlaying()) if (auto q=pos->getPpqPosition()) e.beat=*q;
        }
        auto it=midi.begin();
        for (int n=0;n<buf.getNumSamples();++n) {
            for (;it!=midi.end() && (*it).samplePosition<=n;++it) {
                auto m=(*it).getMessage();
                if (m.isNoteOn()) e.noteOn(m.getNoteNumber());
                else if (m.isNoteOff()) e.noteOff(m.getNoteNumber());
                else if (m.isAllNotesOff()||m.isAllSoundOff()) e.reset();
            }
            float l,r; e.process((float)bpm,l,r);
            buf.setSample(0,n,l); if (buf.getNumChannels()>1) buf.setSample(1,n,r);
        }
    }
    int getNumPrograms() override { return (int)std::size(presets); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int n) override {
        program=juce::jlimit(0,getNumPrograms()-1,n);
        for (int i=0;i<NumP;++i) state.getParameter("p"+juce::String(i))->setValueNotifyingHost(presets[program].v[i]/100.f);
    }
    const juce::String getProgramName(int n) override { return presets[n].name; }
    void changeProgramName(int,const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& d) override {
        auto s=state.copyState(); s.setProperty("program",program,nullptr);
        if (auto x=s.createXml()) copyXmlToBinary(*x,d);
    }
    void setStateInformation(const void* d,int n) override {
        if (auto x=getXmlFromBinary(d,n)) { auto s=juce::ValueTree::fromXml(*x); program=s.getProperty("program",0); state.replaceState(s); }
    }
    const juce::String getName() const override { return "AbyssPad"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 12; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
};

struct Editor : juce::AudioProcessorEditor {
    AbyssPad& h; juce::ComboBox box; juce::Slider k[NumP]; juce::Label lab[NumP];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att[NumP];
    Editor(AbyssPad& p) : AudioProcessorEditor(p), h(p) {
        addAndMakeVisible(box);
        for (int i=0;i<h.getNumPrograms();++i) box.addItem(h.getProgramName(i),i+1);
        box.setSelectedId(h.program+1,juce::dontSendNotification);
        box.onChange=[this]{ h.setCurrentProgram(box.getSelectedId()-1); };
        for (int i=0;i<NumP;++i) {
            k[i].setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            k[i].setTextBoxStyle(juce::Slider::TextBoxBelow,true,80,18);
            k[i].setColour(juce::Slider::rotarySliderFillColourId,juce::Colour::fromHSV(0.3f+(i/4)*0.07f+0.2f,0.8f,1.f,1.f));
            lab[i].setText(names[i],juce::dontSendNotification); lab[i].setJustificationType(juce::Justification::centred);
            addAndMakeVisible(k[i]); addAndMakeVisible(lab[i]);
            att[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(h.state,"p"+juce::String(i),k[i]);
        }
        setSize(440,540);
    }
    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colour(0xff0b0910)); g.setColour(juce::Colour(0xffa6ff3c));
        g.setFont(28.f); g.drawText("ABYSSPAD",20,12,200,34,juce::Justification::left);
    }
    void resized() override {
        box.setBounds(200,16,224,28);
        for (int i=0;i<NumP;++i) { int x=(i%4)*110, y=60+(i/4)*120; lab[i].setBounds(x,y,110,18); k[i].setBounds(x+10,y+18,90,95); }
    }
};
juce::AudioProcessorEditor* AbyssPad::createEditor() { return new Editor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AbyssPad(); }
