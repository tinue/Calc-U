#include "app/SharpPrinters.hpp"

#include "Connector/PlotterPaperOutput.hpp"
#include "Ce126p/Ce126pPaper.hpp"
#include "Machine/Catalogue1403.hpp"
#include "Machine/SharpCatalogue.hpp"

namespace cu1600 {

std::vector<calcu::paper::PrinterPaper> sharpPrinterPapers() {
    return {
        calcu::paper::PrinterPaper{calcu::machine::PeripheralId{sharp::kCE150}, sharp::ce150PaperDescription()},
        calcu::paper::PrinterPaper{calcu::machine::PeripheralId{sharp::kCE1600P}, sharp::ce1600pPaperDescription()},
        calcu::paper::PrinterPaper{calcu::machine::PeripheralId{c1403::kCe126p}, ce126ppaper::description()},
    };
}

} // namespace cu1600
