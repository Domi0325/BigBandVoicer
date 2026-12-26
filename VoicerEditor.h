#pragma once
// Included by Plugin.cpp after class Voicer. Tabbed controls, A/B, bypass and a
// live diagnostic strip. Every parameter must be listed on a page; a test checks.
struct EditorPage { const char* name; std::vector<const char*> items; }; // "#text" starts a group
inline const std::vector<EditorPage>& editorPages(){
 static const std::vector<EditorPage> pages{
  {"Section",{"#Section","section","style","mode","fill","smart","range","#Instruments","sopranolow","sopranohigh","#v0.3.4 mode only (ATTB, independent modes off)","voices","channel"}},
  {"Lead",{"#Independent lead","indeplead","leadinst","leader","melody","splitnote","splitbelow","leadchannel","harmonypos","#Chord detection","detect","legatotol","chordwin","minchord","leadoverlap","#Sustain and legato","indepsustain","legato","retrigger","settlems","#v0.3.4 lead mode","lead","overlap"}},
  {"Attack",{"#Adaptive attack (Vel. Hard)","jazzattack","preset","attackmix","velprotect","amount","#Per instrument","attackon0","attacktrim0","attackon1","attacktrim1","attackon2","attacktrim2","attackon3","attacktrim3","attackon4","attacktrim4","attackon5","attacktrim5","attackon6","attacktrim6"}},
  {"Dynamics",{"#Lead / Ensemble dynamics","dynon","#Lead (selected lead voice)","leadint","leadscale","leadvmin","leadvmax","leadattack","#Ensemble (everyone else)","ensint","ensscale","ensvmin","ensvmax","ensattack"}},
  {"Organic",{"#Organic CC automation","organic","orgmode","#Organic 2.0: musical context","exprsource","exprfixed","orgcouple","orgseed","onset","#Vibrato depth","auto0","min0","max0","speed0","smooth0","inten0","expr0","viblow","vibhigh","vibcurve","#Vibrato rate","auto1","min1","max1","speed1","smooth1","inten1","expr1","#Dynamic pitch","auto2","min2","max2","speed2","smooth2","inten2","expr2","#Breath noise","auto3","min3","max3","speed3","smooth3","inten3","expr3","#Growl","auto4","min4","max4","speed4","smooth4","inten4","expr4","#Key noise","auto5","min5","max5","speed5","smooth5","inten5","expr5","#Pitch humanizer (pitch bend, legacy)","human","cents","depth","bendrange"}},
  {"Bypass / Test",{"#Bypass","bypassfull","bypassperf","#Single modules","bypvoicing","byplead","bypdetect","bypsustain","bypattack","bypdyn","byporganic","byphuman","#CC test to bigband","cctest","cctarget"}}
 };
 return pages;
}
class ParameterRow final : public juce::Component {
public:
 ParameterRow(Voicer& v,const juce::String& id){
  auto* p=v.params.getParameter(id); jassert(p!=nullptr); name.setText(id=="indeplead"?"Independent lead":id=="leadoverlap"?"Tolerance ms without chord detection":p->getName(80),juce::dontSendNotification); /* host-visible names stay as released */ name.setMinimumHorizontalScale(.75f); addAndMakeVisible(name);
  if(dynamic_cast<juce::AudioParameterBool*>(p)){auto b=std::make_unique<juce::ToggleButton>();button=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(v.params,id,*b);control=std::move(b);}
  else if(auto* c=dynamic_cast<juce::AudioParameterChoice*>(p)){auto b=std::make_unique<juce::ComboBox>();b->addItemList(c->choices,1);combo=std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(v.params,id,*b);control=std::move(b);}
  else {auto b=std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal,juce::Slider::TextBoxRight);b->setTextBoxStyle(juce::Slider::TextBoxRight,false,62,20);b->setScrollWheelEnabled(false);slider=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(v.params,id,*b);b->setDoubleClickReturnValue(true,double(p->convertFrom0to1(p->getDefaultValue())));control=std::move(b);}
  addAndMakeVisible(*control);
 }
 void resized() override{auto r=getLocalBounds().reduced(4,2);name.setBounds(r.removeFromLeft(r.getWidth()*46/100));control->setBounds(r);}
private:
 juce::Label name; std::unique_ptr<juce::Component> control; // attachments go first
 std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> button; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> combo; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> slider;
};
class PageView final : public juce::Viewport {
public:
 PageView(Voicer& v,const EditorPage& page){
  for(auto* item:page.items){
   if(item[0]=='#'){auto l=std::make_unique<juce::Label>(juce::String(),juce::String(juce::CharPointer_UTF8(item+1)));l->setFont(juce::Font(juce::FontOptions(15.f,juce::Font::bold)));l->setColour(juce::Label::textColourId,juce::Colour(0xffe0b050));body.addAndMakeVisible(*l);rows.push_back(std::move(l));heading.push_back(true);}
   else {auto x=std::make_unique<ParameterRow>(v,item);body.addAndMakeVisible(*x);rows.push_back(std::move(x));heading.push_back(false);}
  }
  setViewedComponent(&body,false); setScrollBarsShown(true,false);
 }
 void resized() override{
  Viewport::resized(); const int w=std::max(300,getMaximumVisibleWidth()-4),cols=w>=760?2:1,cw=w/cols; int y=4,col=0;
  for(size_t i=0;i<rows.size();++i){if(heading[i]){if(col){col=0;y+=30;}rows[i]->setBounds(4,y+6,w-8,24);y+=32;}else{rows[i]->setBounds(col*cw,y,cw,30);if(++col==cols){col=0;y+=30;}}}
  body.setSize(w,y+(col?30:0)+8);
 }
private: juce::Component body; std::vector<std::unique_ptr<juce::Component>> rows; std::vector<bool> heading;
};
class VoicerEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
 explicit VoicerEditor(Voicer& v):AudioProcessorEditor(v),voicer(v),tabs(juce::TabbedButtonBar::TabsAtTop){
  title.setText("Big Band Voicer  " BBV_VERSION,juce::dontSendNotification); title.setFont(juce::Font(juce::FontOptions(17.f,juce::Font::bold)));
  strip.setJustificationType(juce::Justification::topLeft); strip.setMinimumHorizontalScale(.7f);
  auto button=[&](juce::TextButton& b,const char* text,std::function<void()> f){b.setButtonText(text);b.onClick=std::move(f);addAndMakeVisible(b);};
  button(slot[0],"A",[this]{voicer.selectSlot(0);refresh();}); button(slot[1],"B",[this]{voicer.selectSlot(1);refresh();});
  button(copy[0],"Copy A to B",[this]{voicer.copySlot(0,1);}); button(copy[1],"Copy B to A",[this]{voicer.copySlot(1,0);});
  button(exportText,"Copy settings",[this]{juce::SystemClipboard::copyTextToClipboard(voicer.settingsAsText());}); button(importText,"Paste settings",[this]{voicer.settingsFromText(juce::SystemClipboard::getTextFromClipboard());refresh();});
  for(auto* c:std::initializer_list<juce::Component*>{&title,&strip,&tabs})addAndMakeVisible(c);
  auto toggle=[&](juce::ToggleButton& b,const char* text,const char* id,std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>& a){b.setButtonText(text);addAndMakeVisible(b);a=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(voicer.params,id,b);};
  toggle(full,"Full bypass","bypassfull",fullA); toggle(perf,"Performance bypass","bypassperf",perfA);
  for(auto& p:editorPages())tabs.addTab(p.name,juce::Colour(0xff2a3238),new PageView(voicer,p),true);
  profile.setTextWhenNothingSelected("Load dynamics profile..."); for(size_t i=0;i<bbv::dynamicsProfiles.size();++i)profile.addItem(juce::String(bbv::dynamicsProfiles[i].name)+(i==0||i==3?"":" (provisional)"),int(i)+1);
  profile.onChange=[this]{if(const int id=profile.getSelectedId()){voicer.loadDynamicsProfile(id-1);profile.setSelectedId(0,juce::dontSendNotification);}}; addAndMakeVisible(profile);
  setResizable(true,false); setResizeLimits(560,420,1600,1200); setSize(860,640); refresh(); startTimerHz(10);
 }
 void resized() override{
  auto r=getLocalBounds().reduced(8,6); auto top=r.removeFromTop(28); title.setBounds(top.removeFromLeft(230)); full.setBounds(top.removeFromLeft(110)); perf.setBounds(top.removeFromLeft(170)); profile.setBounds(top.reduced(0,2));
  auto bar=r.removeFromTop(30).reduced(0,2); for(auto& b:slot){b.setBounds(bar.removeFromLeft(44));bar.removeFromLeft(4);} for(auto& b:copy){b.setBounds(bar.removeFromLeft(96));bar.removeFromLeft(4);} bar.removeFromLeft(12); exportText.setBounds(bar.removeFromLeft(108));bar.removeFromLeft(4);importText.setBounds(bar.removeFromLeft(112));
  strip.setBounds(r.removeFromTop(108)); tabs.setBounds(r);
 }
 void paint(juce::Graphics& g) override{g.fillAll(juce::Colour(0xff20272c));}
private:
 void timerCallback() override{refresh();}
 void refresh(){strip.setText(voicer.describe(),juce::dontSendNotification);for(int i=0;i<2;++i)slot[i].setColour(juce::TextButton::buttonColourId,juce::Colour(voicer.currentSlot()==i?0xffb07a20:0xff3a454c));}
 Voicer& voicer; juce::Label title,strip; juce::TextButton slot[2],copy[2],exportText,importText; juce::ToggleButton full,perf; juce::ComboBox profile; std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> fullA,perfA; juce::TabbedComponent tabs;
};
