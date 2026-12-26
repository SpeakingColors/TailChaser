// The plugin window every Studio 87 kit plugin shares: walnut sides, header with presets, dialogs, size, settings file.
#pragma once
#include "Kit.h"
#include "Studio87Link.h"
#include "catui/CatLookAndFeel.h"

namespace kit
{
struct Product
{
    String name, repo, version, about; juce::StringArray guide; int w = 980, h = 600; float base = 1.2f; juce::uint32 caption = 0; const char* logoSvg = nullptr;
    struct Choice { String title, key; juce::StringArray names; int def = 0; }; bool wide = false; std::vector<juce::Colour> gradient; std::vector<Choice> choices;      // extra rows in Settings
};
class Shell : public juce::Component
{
public:
    static constexpr int cheek = 24, headH = 44;
    Shell(Product pr, Presets& ps) : prod(std::move(pr)), presets(ps), laf(ui), prev(ui, "<", "Previous preset"), next(ui, ">", "Next preset"), name(ui, "", "Click to open the preset list."), save(ui, "Save", "Save your settings as a preset. You choose whether to overwrite or save as new."), more(ui, "More", "Rename, delete, export or import presets."), ren(ui, "Rename", "Rename your preset."), del(ui, "Delete", "Delete your own preset. Factory presets cannot be deleted."), exp(ui, "Export", "Show this preset as text you can copy and share."), imp(ui, "Import", "Load a preset from copied text."), guide(ui, "Guide", "Shows the controls and shortcuts."), settings(ui, "Settings", "Info bubbles, colour scheme and drawing speed."), about(ui, "About & Support", "Version, licence, updates and support."), zoom(ui, "100%", "Window size: 75, 100, 125, 150, 200 %. Drag the lower right corner for any size. Double click a wood side for 100 %."), bubbles(this, ui)
    {
        juce::PropertiesFile::Options o; o.applicationName = "settings"; o.filenameSuffix = "xml"; file = std::make_unique<juce::PropertiesFile>(Presets::root(prod.name).getChildFile("settings.xml"), o);
        ui.caption = prod.caption; ui.look = juce::jlimit(0, 2, file->getIntValue("look", 1)); ui.tips = file->getBoolValue("bubbles", true); ui.power = file->getBoolValue("power", false); laf.refresh(); setLookAndFeel(&laf); bubbles.setLookAndFeel(&laf);
        if (auto x = juce::parseXML(String::fromUTF8(prod.logoSvg))) logo = juce::Drawable::createFromSVG(*x);
        for (auto* b : { &prev, &name, &next, &save, &guide, &settings, &about, &zoom }) addAndMakeVisible(b); if (prod.wide) for (auto* b : { &ren, &del, &exp, &imp }) addAndMakeVisible(b); else addAndMakeVisible(more); name.h = 14; name.screen = true;
        prev.onClick = [this] { presets.step(-1); }; next.onClick = [this] { presets.step(1); }; name.onClick = [this] { openList(); }; save.onClick = [this] { saveDialog(); }; more.onClick = [this] { moreMenu(); }; ren.onClick = [this] { renameDialog(); }; del.onClick = [this] { deleteDialog(); }; exp.onClick = [this] { exportDialog(); }; imp.onClick = [this] { importDialog(); }; guide.onClick = [this] { guideDialog(); }; settings.onClick = [this] { settingsDialog(); }; about.onClick = [this] { aboutDialog(); };
        zoom.onClick = [this] { for (float z : { .75f, 1.f, 1.25f, 1.5f, 2.f }) if (z > scale + .02f) { if (onZoom) onZoom(z); return; } if (onZoom) onZoom(.75f); };
        setSize(prod.w, prod.h); layoutHeader();
    }
    ~Shell() override { bubbles.setLookAndFeel(nullptr); setLookAndFeel(nullptr); }
    RI content() const { return { cheek + 8, headH + 6, getWidth() - 2 * cheek - 16, getHeight() - headH - 14 }; }
    int setting(const String& k, int def) const { return file->getIntValue(k, def); }
    void set(const String& k, const juce::var& v) { file->setValue(k, v); file->saveIfNeeded(); }
    void setScale(float s) { scale = s; const auto t = String(juce::roundToInt(s * 100)) + "%"; if (zoom.text != t) { zoom.text = t; zoom.repaint(); } }
    void refreshName() { const int i = presets.index(); const bool mod = i >= 0 && presets.modified(); const auto t = (i >= 0 ? presets.current() : String("Custom")) + (mod ? " *" : ""); if (t != name.text) { name.text = t; name.repaint(); } }
    std::function<void(float)> onZoom; std::function<void()> onSettings;
    Ui ui; Product prod; Presets& presets;

    void paint(Graphics& g) override
    {
        const auto& L = ui.L(); g.fillAll(L.pg); g.setColour(L.pn); g.fillRect(cheek, 0, getWidth() - 2 * cheek, headH); g.setColour(L.ln); g.fillRect(cheek, headH - 1, getWidth() - 2 * cheek, 1); catui::drawWoodCheeks(g, getLocalBounds(), cheek);
        if (logo) logo->drawWithin(g, { cheek + 8.f, 4, 36, 36 }, juce::RectanglePlacement::centred, 1); const int nw = juce::GlyphArrangement::getStringWidthInt(fBold(20, .06f), prod.name.toUpperCase()); if (prod.gradient.size() == 3) { juce::ColourGradient gr(prod.gradient[0], cheek + 51.f, 0, prod.gradient[2], cheek + 51.f + (float) nw, 0, false); gr.addColour(.55, prod.gradient[1]); g.setGradientFill(gr); } else g.setColour(L.ttl);
        g.setFont(fBold(20, .06f)); g.drawText(prod.name.toUpperCase(), cheek + 51, 4, 180, 23, juce::Justification::centredLeft, false);
        g.setColour(L.cap); g.setFont(fSemi(11, .14f)); g.drawText("STUDIO 87   v" + prod.version, cheek + 51, 25, 180, 14, juce::Justification::centredLeft, false);
    }
    void mouseDoubleClick(const juce::MouseEvent& e) override { if ((e.x < cheek || e.x > getWidth() - cheek) && onZoom) onZoom(1.f); }
    Dialog* dialog(const String& t) { return new Dialog(ui, t); }
    void message(const String& t, const String& l) { auto* d = dialog(t); d->line(l); d->action("Close", true); d->open(*this, 460); }

private:
    void layoutHeader()
    {
        const int h = 24, y = 10; const int nameW = juce::GlyphArrangement::getStringWidthInt(fBold(20, .06f), prod.name.toUpperCase()); int x = cheek + 51 + juce::jmax(nameW, 112) + 14; prev.setBounds(x, y, 22, h); x += 25; name.setBounds(x, y, 178, h); x += 181; next.setBounds(x, y, 22, h); x += 25; save.setBounds(x, y, save.fit(), h); x += save.getWidth() + 3; if (prod.wide) for (auto* b : { &ren, &del, &exp, &imp }) { b->setBounds(x, y, b->fit(7), h); x += b->getWidth() + 3; } else more.setBounds(x, y, more.fit(), h);
        int r = getWidth() - cheek - 8; for (auto* b : { &zoom, &about, &settings, &guide }) { const int w = b == &zoom ? 48 : b->fit(); r -= w; b->setBounds(r, y, w, h); r -= 4; }
    }
    void openList()
    {
        auto* m = new Menu(ui); const auto& l = presets.all(); const int cur = presets.index(); m->head("Factory"); bool own = false; for (int i = 0; i < (int) l.size(); ++i) { if (l[(size_t) i].user && ! own) { own = true; m->head("Yours"); } m->item(l[(size_t) i].name, i == cur, [this, i] { presets.load(i); }); } m->open(*this, name.getBounds());
    }
    void moreMenu() { auto* m = new Menu(ui); m->item("Rename", false, [this] { renameDialog(); }); m->item("Delete", false, [this] { deleteDialog(); }); m->item("Export", false, [this] { exportDialog(); }); m->item("Import", false, [this] { importDialog(); }); m->item("Open my presets folder", false, [this] { presets.dir().createDirectory(); presets.dir().startAsProcess(); }); m->open(*this, more.getBounds()); }
    static juce::TextEditor* field(const String& t, bool multi = false) { auto* e = new juce::TextEditor(); e->setMultiLine(multi, true); e->setFont(multi ? fMono(11) : fMed(14)); if (! multi) e->setInputRestrictions(40); e->setText(t, false); e->setPopupMenuEnabled(false); e->setScrollbarsShown(false); e->selectAll(); return e; }
    void saveDialog()
    {
        const int i = presets.index(); const bool own = i >= 0 && presets.all()[(size_t) i].user; auto* d = dialog("Save preset"); d->line(own ? "Name for your preset." : "Name for your own preset. Factory presets stay as they are."); auto* e = d->add(field(own ? presets.current() : presets.current() + " copy"), 28);
        e->onReturnKey = [d] { d->keyPressed(juce::KeyPress(juce::KeyPress::returnKey)); }; e->onEscapeKey = [d] { d->close(); }; d->action("Cancel");
        d->action("Save", true, [this, e] { const auto n = Presets::clean(e->getText()); if (n.isEmpty()) return false; if (presets.exists(n)) overwriteDialog(n); else if (! presets.save(n)) message("Save preset", "The preset could not be written. Is the disk full?"); return true; }); d->open(*this, 460);
    }
    void overwriteDialog(const String& n) { auto* d = dialog("Overwrite?"); d->line("You already have a preset called " + n + "."); d->action("Cancel"); d->action("Save as new", false, [this, n] { String m = n; for (int k = 2; presets.exists(m); ++k) m = n + " " + String(k); presets.save(m); return true; }); d->action("Overwrite", true, [this, n] { presets.save(n); return true; }); d->open(*this, 460); }
    void renameDialog() { const int i = presets.index(); auto* d = dialog("Rename preset"); if (i < 0 || ! presets.all()[(size_t) i].user) d->line("Factory presets cannot be renamed; this saves your own copy with the new name."); auto* e = d->add(field(presets.current()), 28); e->onReturnKey = [d] { d->keyPressed(juce::KeyPress(juce::KeyPress::returnKey)); }; e->onEscapeKey = [d] { d->close(); }; d->action("Cancel"); d->action("Rename", true, [this, e] { return presets.rename(e->getText()); }); d->open(*this, 460); }
    void deleteDialog() { const int i = presets.index(); if (i < 0 || ! presets.all()[(size_t) i].user) { message("Delete preset", "Factory presets cannot be deleted. Only your own presets can."); return; } auto* d = dialog("Delete preset"); d->line("Delete " + presets.current() + "?"); d->action("Cancel"); d->action("Delete", true, [this] { presets.removeCurrent(); return true; }); d->open(*this, 420); }
    void exportDialog() { auto* d = dialog("Export preset"); d->line("Copy this text and keep it anywhere, or send it to a friend. Import loads it again."); const auto t = presets.text(presets.current()); auto* e = d->add(field(t, true), 190); e->setReadOnly(true); d->action("Copy", false, [t] { juce::SystemClipboard::copyTextToClipboard(t); return false; }); d->action("Close", true); d->open(*this); }
    void importDialog() { auto* d = dialog("Import preset"); d->line("Paste exported preset text. Unknown fields are ignored and values are checked."); auto* e = d->add(field({}, true), 190); d->action("Cancel"); d->action("Import", true, [this, e] { if (presets.importText(e->getText())) return true; e->setTextToShowWhenEmpty("That text is not a valid preset.", ui.L().clip); e->clear(); return false; }); d->open(*this); }
    void guideDialog() { auto* d = dialog("Guide"); for (auto& s : prod.guide) d->bullet(s); d->action("Close", true); d->open(*this, 620); }
    void settingsDialog()
    {
        auto* d = dialog("Settings"); auto onOff = [](bool b) { return b ? "On" : "Off"; };
        auto* b = d->row("Info bubbles", onOff(ui.tips), ui.tips); b->onClick = [this, b, onOff] { ui.tips = ! ui.tips; b->setToggleState(ui.tips, juce::dontSendNotification); b->text = onOff(ui.tips); b->repaint(); set("bubbles", ui.tips); };
        auto* p = d->row("Power saving (slower drawing)", onOff(ui.power), ui.power); p->onClick = [this, p, onOff] { ui.power = ! ui.power; p->setToggleState(ui.power, juce::dontSendNotification); p->text = onOff(ui.power); p->repaint(); set("power", ui.power); if (onSettings) onSettings(); };
        auto* l = d->row("Colour scheme (click to change)", ui.L().name); l->onClick = [this, l, d] { ui.look = (ui.look + 1) % 3; laf.refresh(); l->text = ui.L().name; set("look", ui.look); d->relayout(); if (onSettings) onSettings(); getTopLevelComponent()->repaint(); };
        for (auto& c : prod.choices) { auto* q = d->row(c.title + " (click to change)", c.names[juce::jlimit(0, c.names.size() - 1, setting(c.key, c.def))]); q->onClick = [this, q, d, c] { const int n = (setting(c.key, c.def) + 1) % c.names.size(); set(c.key, n); q->text = c.names[n]; d->relayout(); if (onSettings) onSettings(); }; }
        d->line("These are saved for " + prod.name + " on this computer, not in presets or projects."); d->action("Close", true); d->open(*this, 520);
    }
    void aboutDialog()
    {
        auto* d = dialog("About & Support"); d->line(prod.name + " " + prod.version + " by Studio 87. " + prod.about); d->bullet("Free and open source, licence AGPL-3.0-or-later. It collects nothing and never goes online."); d->bullet("Your presets live in " + presets.dir().getFullPathName() + ". Uninstalling keeps them unless you choose to delete them."); d->bullet("If you like it, a tip on Ko-fi keeps new plugins coming: ko-fi.com/studio87");
        const auto id = prod.repo.toStdString(); d->action("Ko-fi", false, [] { juce::URL("https://ko-fi.com/studio87").launchInDefaultBrowser(); return false; }); d->action(studio87link::githubButtonText(), false, [id] { studio87link::openGitHub(id.c_str()); return false; });
        d->action(studio87link::buttonText(), false, [this, id] { if (! juce::URL(String(studio87link::updaterUrl(id))).launchInDefaultBrowser()) { studio87link::openGitHub(id.c_str()); message("Gear Updater", studio87link::fallbackNote()); } return false; }); d->action("Close", true); d->open(*this, 620);
    }
    KitLaf laf; std::unique_ptr<juce::Drawable> logo; std::unique_ptr<juce::PropertiesFile> file; float scale = 1;
protected:
    Btn prev, next, name, save, more, ren, del, exp, imp, guide, settings, about, zoom; Bubbles bubbles;
};

/** Scales a Shell as one picture, keeps the shape while resizing and remembers the size. */
class ShellEditor : public juce::AudioProcessorEditor
{
public:
    ShellEditor(juce::AudioProcessor& p, Shell& s) : juce::AudioProcessorEditor(p), shell(s)
    {
        addAndMakeVisible(shell); shell.setBounds(0, 0, shell.prod.w, shell.prod.h); const float kBase = shell.prod.base, w = shell.prod.w * kBase, h = shell.prod.h * kBase;      // 100 % on screen can be a little larger than the design
        shell.onZoom = [this, w, h](float z) { setSize(juce::roundToInt(w * z), juce::roundToInt(h * z)); }; setResizable(true, true); getConstrainer()->setFixedAspectRatio(w / h); setResizeLimits(juce::roundToInt(w * .5f), juce::roundToInt(h * .5f), juce::roundToInt(w * 2.5f), juce::roundToInt(h * 2.5f));
        const float z = juce::jlimit(.5f, 2.5f, (float) shell.setting("zoom", 100) / 100); setSize(juce::roundToInt(w * z), juce::roundToInt(h * z)); ready = true;
    }
    void resized() override { const float kBase = shell.prod.base, s = juce::jmin((float) getWidth() / (float) shell.prod.w, (float) getHeight() / (float) shell.prod.h); shell.setTransform(juce::AffineTransform::scale(s)); shell.setScale(s / kBase); if (ready) shell.set("zoom", juce::roundToInt(s / kBase * 100)); }
    void paint(Graphics& g) override { g.fillAll(shell.ui.L().pg); }
private:
    Shell& shell; bool ready = false;
};
}
