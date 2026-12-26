// Interface tour for the manual, taken from the real window: a numbered badge on every control, its name and its info bubble.
#pragma once
#include "kit/Shell.h"
namespace kit
{
inline void writeTour(juce::Component& ed, Shell& body, const juce::File& dir)
{
    dir.createDirectory(); auto im = ed.createComponentSnapshot(ed.getLocalBounds(), true, 2.f); Graphics g(im); juce::Array<juce::var> list; int n = 0;
    std::function<void(juce::Component&)> walk = [&](juce::Component& c)
    {
        for (auto* k : c.getChildren())
        {
            if (! k->isVisible() || dynamic_cast<juce::TooltipWindow*>(k)) continue; auto* t = dynamic_cast<juce::TooltipClient*>(k); const auto tip = t ? t->getTooltip() : String(); auto title = k->getTitle(); if (title.isEmpty()) if (auto* nm = dynamic_cast<Tipped*>(k)) title = nm->getName(); const bool seg = dynamic_cast<Seg*>(k) != nullptr;
            if (tip.isNotEmpty())
            {
                const auto r = (ed.getLocalArea(k, k->getLocalBounds()).toFloat() * 2.f); const juce::Point<float> p { juce::jmax(20.f, r.getX() + 8), juce::jmax(20.f, r.getY() + 6) }; ++n; g.setColour(juce::Colours::black); g.fillEllipse(p.x - 17, p.y - 17, 34, 34); g.setColour(Colour(0xffFF1383)); g.fillEllipse(p.x - 15, p.y - 15, 30, 30); g.setColour(juce::Colours::white); g.setFont(fBold(18, 0)); g.drawText(String(n), RF(p.x - 16, p.y - 15, 32, 30), juce::Justification::centred, false);
                auto* o = new juce::DynamicObject(); o->setProperty("n", n); o->setProperty("name", title.isNotEmpty() ? title : tip.upToFirstOccurrenceOf(".", false, false).substring(0, 40)); o->setProperty("tip", tip); list.add(juce::var(o));
            }
            if (! seg) walk(*k);
        }
    };
    walk(body); auto f = dir.getChildFile("window.png"); f.deleteFile(); { juce::FileOutputStream s(f); juce::PNGImageFormat().writeImageToStream(im, s); } dir.getChildFile("tour.json").replaceWithText(juce::JSON::toString(juce::var(list)), false, false, "\n");
}
}
