// Export PDF (io/pdf, state/file_jobs.hpp). The tests read the text of the
// file, which is written without compression.

namespace
{
std::string pdfOf(const std::string& body) { return pdf::toString(rasterDoc(body, 200, 100)); }

std::size_t countOf(const std::string& text, const std::string& what)
{
    std::size_t n = 0;
    for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
        ++n;
    return n;
}
bool pdfHas(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }
} // namespace

TEST_CASE("PDF: numbers are plain decimals", "[pdf]")
{
    REQUIRE(pdf::num(0.0) == "0");
    REQUIRE(pdf::num(-0.000001) == "0");
    REQUIRE(pdf::num(1e-7) == "0");
    REQUIRE(pdf::num(12.5) == "12.5");
    REQUIRE(pdf::num(1e9) == "1000000000");
    REQUIRE(pdf::num(std::numeric_limits<double>::infinity()) == "0");
}

TEST_CASE("PDF: every object is where the cross-reference table says", "[pdf]")
{
    const std::string file = pdfOf("<rect width='10' height='10' fill='#f00' opacity='0.5'/>");
    REQUIRE(file.starts_with("%PDF-1.4\n"));
    REQUIRE(file.ends_with("%%EOF\n"));
    const std::size_t table = std::stoul(file.substr(file.rfind("startxref\n") + 10));
    REQUIRE(file.compare(table, 7, "xref\n0 ") == 0);
    const std::size_t count = std::stoul(file.substr(table + 7));
    std::size_t entry = file.find("65535 f \n", table) + 9;
    for (std::size_t id = 1; id < count; ++id, entry += 20)
    {
        const std::string expected = std::to_string(id) + " 0 obj\n";
        REQUIRE(file.compare(std::stoul(file.substr(entry, 10)), expected.size(), expected) == 0);
    }
}

TEST_CASE("PDF: a shape is a path, filled then stroked, on a page in points", "[pdf]")
{
    const std::string file = pdfOf("<rect x='10' y='20' width='30' height='40' fill='#f00' stroke='#00f' "
                                   "stroke-width='4' stroke-linecap='round' stroke-dasharray='5 2'/>");
    REQUIRE(pdfHas(file, "/MediaBox [0 0 150 75]"));
    REQUIRE(pdfHas(file, "0.75 0 0 -0.75 0 75 cm"));
    REQUIRE(pdfHas(file, "1 0 0 rg\n10 20 m\n40 20 l\n40 60 l\n10 60 l\n"));
    REQUIRE(pdfHas(file, "h\nf\nQ\n"));
    REQUIRE(pdfHas(file, "0 0 1 RG\n4 w 1 J 0 j 4 M\n[5 2] 0 d\n"));
    REQUIRE(pdfHas(file, "h\nS\nQ\n"));
    REQUIRE_FALSE(pdfHas(file, "/Image"));
    REQUIRE_FALSE(pdfHas(file, "/Font"));
}

TEST_CASE("PDF: curves and the even-odd rule are kept", "[pdf]")
{
    const std::string file = pdfOf("<path d='M10 50 C10 0 90 0 90 50 Z' fill-rule='evenodd'/>");
    REQUIRE(pdfHas(file, "10 50 m\n10 0 90 0 90 50 c\n"));
    REQUIRE(pdfHas(file, "f*\n"));
}

TEST_CASE("PDF: alpha goes into graphics states, and equal ones are shared", "[pdf]")
{
    const std::string file = pdfOf("<rect width='10' height='10' fill='#f00' fill-opacity='0.2'/>"
                                   "<rect x='20' width='10' height='10' fill='#0f0' fill-opacity='0.2'/>");
    REQUIRE(countOf(file, "/Type /ExtGState /ca 0.2") == 1);
    REQUIRE(countOf(file, " gs\n") == 2);
}

TEST_CASE("PDF: gradients stay vectors", "[pdf]")
{
    const std::string solid = "<linearGradient id='g'><stop offset='0' stop-color='#f00'/>"
                              "<stop offset='1' stop-color='#00f'/></linearGradient>";
    const std::string linear = pdfOf(solid + "<rect width='100' height='10' fill='url(#g)' stroke='url(#g)'/>");
    REQUIRE(countOf(linear, "/ShadingType 2") == 2);
    REQUIRE(pdfHas(linear, "/Pattern cs /P"));
    REQUIRE(pdfHas(linear, "/Pattern CS /P"));
    REQUIRE_FALSE(pdfHas(linear, "/SMask"));

    const std::string radial = pdfOf("<radialGradient id='g'><stop offset='0' stop-color='#f00'/>"
                                     "<stop offset='1' stop-color='#f00' stop-opacity='0'/></radialGradient>"
                                     "<rect width='100' height='10' fill='url(#g)'/>");
    REQUIRE(countOf(radial, "/ShadingType 3") == 2); // the colors, and the alpha
    REQUIRE(pdfHas(radial, "/SMask << /S /Luminosity /G "));
    REQUIRE(pdfHas(radial, "/CS /DeviceGray"));
}

TEST_CASE("PDF: a clipping mask cuts and is not painted", "[pdf]")
{
    const std::string file = pdfOf("<clipPath id='c'><rect x='1' y='2' width='3' height='4'/></clipPath>"
                                   "<g clip-path='url(#c)'><rect width='50' height='50' fill='#f00'/></g>");
    REQUIRE(pdfHas(file, "q\n1 2 m\n4 2 l\n4 6 l\n1 6 l\n"));
    REQUIRE(pdfHas(file, "W n\n"));
    REQUIRE(countOf(file, "\nf\n") == 1);
}

TEST_CASE("PDF: group opacity and blend modes are transparency groups", "[pdf]")
{
    const std::string faded = pdfOf("<g opacity='0.5'><rect width='10' height='10'/><rect width='5' height='5'/></g>");
    REQUIRE(pdfHas(faded, "/ca 0.5 /CA 0.5 /BM /Normal"));
    REQUIRE(pdfHas(faded, "/S /Transparency /I true /CS /DeviceRGB"));

    const std::string mixed = pdfOf("<rect width='10' height='10' style='mix-blend-mode:multiply'/>");
    REQUIRE(pdfHas(mixed, "/BM /Multiply"));
}

TEST_CASE("PDF: hidden art is left out", "[pdf]")
{
    REQUIRE_FALSE(pdfHas(pdfOf("<rect width='10' height='10' fill='#f00' display='none'/>"), " rg\n"));
}

TEST_CASE("PDF: a page per artboard, the artwork written once", "[pdf]")
{
    Document doc = rasterDoc("<rect width='10' height='10' fill='#f00'/>", 200, 100);
    Artboard second = doc.artboards.front();
    second.x = 300;
    second.y = -40;
    second.width = 40;
    second.height = 80;
    doc.artboards.push_back(second);

    const std::string all = pdf::toString(doc);
    REQUIRE(pdfHas(all, "/Type /Pages /Count 2"));
    REQUIRE(pdfHas(all, "0.75 0 0 -0.75 -225 30 cm"));
    REQUIRE(pdfHas(all, "/BBox [0 -40 340 100]"));
    REQUIRE(countOf(all, "1 0 0 rg") == 1);

    const std::string one = pdf::toString(doc, 1);
    REQUIRE(pdfHas(one, "/Type /Pages /Count 1"));
    REQUIRE(pdfHas(one, "/MediaBox [0 0 30 60]"));
}

TEST_CASE("Export PDF writes the file and leaves the document unsaved", "[file_jobs][pdf]")
{
    const auto path = tempLitevector("vector_jobs_export.pdf");
    AppState s;
    const bool dirty = s.dirty();
    const std::string before = s.currentPath;
    REQUIRE(exportPdfAsync(s, path, false));
    REQUIRE(s.currentPath == before);
    REQUIRE(s.dirty() == dirty);
    REQUIRE(readAll(path) == pdf::toString(s.drawing.document(), 0));
    std::filesystem::remove(path);
}

TEST_CASE("A failed PDF export says so", "[file_jobs][pdf]")
{
    AppState s;
    JobResult result = JobResult::Ok;
    exportPdfAsync(s, tempLitevector("vector_no_such_dir_p/x.pdf"), true, [&result](JobResult r) { result = r; });
    REQUIRE(result == JobResult::Failed);
    REQUIRE(s.notice.current() == "Could not export x.pdf");
}

TEST_CASE("PDF name follows the document's", "[pdf]")
{
    REQUIRE(pdfName("logo.litevector") == "logo.pdf");
    REQUIRE(pdfName("Untitled") == "untitled.pdf");
}
