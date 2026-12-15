#define JUCE_CORE_INCLUDE_NATIVE_HEADERS 1
#define JUCE_CORE_INCLUDE_OBJC_HELPERS 1
#define JUCE_GRAPHICS_INCLUDE_COREGRAPHICS_HELPERS 1
#include "GuitarSheet.h"

namespace crest::guitar {
using namespace juce;
namespace {
void printChord(Graphics &g, Rectangle<int> box, const Slot &slot, int index, LabelMode labels) {
    auto chord = sheetChord(slot, slot.guitarGrip ? std::vector<Grip>{} : suggestedGrips(slot.chord));
    g.setColour(Colour(0xffbac4c8));
    g.drawRoundedRectangle(box.toFloat(), 5, .8f);
    box.reduce(8, 6);
    g.setColour(Colour(0xff19282c));
    g.setFont(FontOptions(10.f, Font::bold));
    g.drawText("SLOT  " + String(index + 1), box.removeFromTop(13), Justification::centredLeft);
    g.setFont(FontOptions(18.f, Font::bold));
    g.drawFittedText(chord.name, box.removeFromTop(24), Justification::centredLeft, 1);
    g.setFont(FontOptions(11.f));
    if (chord.grip) {
        g.drawText(fretText(*chord.grip), box.removeFromBottom(16), Justification::centred);
        drawGrip(g, box, *chord.grip, chord.root, labels, Colour(0xff17292e));
    } else g.drawText(chord.rest ? String(slot.quarterBars * .25) + " bar" + (slot.quarterBars == 4 ? "" : "s") : "No grip selected", box, Justification::centred);
}
void printSheet(Graphics &g, const Sketch &sketch, int firstFret, LabelMode labels) {
    g.fillAll(Colours::white);
    g.setColour(Colour(0xff276b69));
    g.setFont(FontOptions(11.f, Font::bold));
    g.drawText("CREST COMPOSER   /   GUITAR SHEET", 28, 16, 550, 18, Justification::centredLeft);
    g.setColour(Colour(0xff17292e));
    g.setFont(FontOptions(26.f, Font::bold));
    g.drawFittedText(sketch.name, 28, 37, 430, 34, Justification::centredLeft, 1);
    g.setFont(FontOptions(16.f));
    g.drawText(scaleTitle(sketch.scale), 458, 37, 306, 34, Justification::centredRight);
    NeckMap{{28, 80, 736, 145}, firstFret}.draw(g, harmony::relativeMode(sketch.scale, sketch.scale.tonic), silentGrip, labels, nullptr);
    for (int i = 0; i < int(sketch.slots.size()); ++i)
        printChord(g, {28 + (i % 4) * 186, 243 + (i / 4) * 166, 178, 156}, sketch.slots[i], i, labels);
    g.setColour(Colour(0xff485b62));
    g.setFont(FontOptions(11.f));
    String legend = "E A D G B E (low to high)    /    x = muted    0 = open    /    ";
    legend += labels == LabelMode::notes ? "Note names" : "Intervals from scale tonic or chord root";
    g.drawText(legend, 28, 576, 736, 18, Justification::centredLeft);
}
}
MemoryBlock sheetPdf(const Sketch &sketch, int firstFret, LabelMode labels) {
    CFUniquePtr<CFMutableDataRef> data(CFDataCreateMutable(nullptr, 0));
    CFUniquePtr<CGDataConsumerRef> output(CGDataConsumerCreateWithCFData(data.get()));
    const CGRect page = CGRectMake(0, 0, 792, 612); // US Letter, landscape
    CFUniquePtr<CGContextRef> pdf(CGPDFContextCreate(output.get(), &page, nullptr));
    if (!pdf) throw std::runtime_error("Could not create the guitar sheet PDF.");
    CGPDFContextBeginPage(pdf.get(), nullptr);
    {
        CoreGraphicsContext context(pdf.get(), page.size.height);
        Graphics g(context);
        printSheet(g, sketch, firstFret, labels);
    }
    CGPDFContextEndPage(pdf.get());
    CGPDFContextClose(pdf.get());
    return {CFDataGetBytePtr(data.get()), size_t(CFDataGetLength(data.get()))};
}
}
