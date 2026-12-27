#include "ocr.h"

#include <windows.h>
#include <inspectable.h>
#include <objbase.h>
#include <wincodec.h>
#include <winstring.h>

#include <algorithm>
#include <cmath>

// The text recognition and the PDF pages of Windows 10 and 11 are WinRT classes. MinGW has no headers for them, so the parts
// that are used are declared here by hand. Names, order and ids are those of Windows.Foundation.UniversalApiContract.

namespace aoc {

// These must not stand in an unnamed namespace: the compiler would see that nothing in this file implements them, take every
// call for impossible and put a crash in its place.
namespace windows_runtime {

#define CALL virtual HRESULT STDMETHODCALLTYPE

struct Async : IInspectable { CALL putCompleted(void*) = 0; CALL getCompleted(void**) = 0; CALL results(void*) = 0; };
/// The same without a result. Its last function takes nothing: one argument more would break the stack of a 32-bit program.
struct Action : IInspectable { CALL putCompleted(void*) = 0; CALL getCompleted(void**) = 0; CALL results() = 0; };
struct AsyncInfo : IInspectable { CALL id(UINT32*) = 0; CALL status(INT32*) = 0; CALL error(HRESULT*) = 0; CALL cancel() = 0; CALL close() = 0; };
struct Vector : IInspectable { CALL at(UINT32, void**) = 0; CALL size(UINT32*) = 0; };
struct SizeF { float w, h; };
struct RectF { float x, y, w, h; };

struct PdfStatics : IInspectable { CALL loadFile(void*, Async**) = 0; CALL loadFile2(void*, HSTRING, Async**) = 0; CALL loadStream(IInspectable*, Async**) = 0; CALL loadStream2(IInspectable*, HSTRING, Async**) = 0; };
struct RenderOptions : IInspectable {
    CALL getSource(RectF*) = 0; CALL putSource(RectF) = 0; CALL getWidth(UINT32*) = 0; CALL putWidth(UINT32) = 0; CALL getHeight(UINT32*) = 0; CALL putHeight(UINT32) = 0;
};
struct WinPage : IInspectable { CALL render(IInspectable*, Action**) = 0; CALL renderWith(IInspectable*, RenderOptions*, Action**) = 0; CALL prepare(Action**) = 0; CALL index(UINT32*) = 0; CALL size(SizeF*) = 0; };
struct WinPdf : IInspectable { CALL page(UINT32, WinPage**) = 0; CALL count(UINT32*) = 0; };

struct Language : IInspectable { CALL tag(HSTRING*) = 0; };
struct OcrWord : IInspectable { CALL box(RectF*) = 0; CALL text(HSTRING*) = 0; };
struct OcrLine : IInspectable { CALL words(Vector**) = 0; CALL text(HSTRING*) = 0; };
struct OcrResult : IInspectable { CALL lines(Vector**) = 0; CALL angle(void**) = 0; CALL text(HSTRING*) = 0; };
struct OcrEngine : IInspectable { CALL recognize(IInspectable*, Async**) = 0; CALL language(Language**) = 0; };
struct OcrStatics : IInspectable { CALL largest(UINT32*) = 0; CALL languages(Vector**) = 0; CALL supported(Language*, boolean*) = 0; CALL fromLanguage(Language*, OcrEngine**) = 0; CALL fromProfile(OcrEngine**) = 0; };
struct Buffer : IInspectable { CALL capacity(UINT32*) = 0; CALL getLength(UINT32*) = 0; CALL putLength(UINT32) = 0; };
struct BufferBytes : IUnknown { CALL bytes(BYTE**) = 0; };
struct BitmapStatics : IInspectable {
    CALL copy(IInspectable*, IInspectable**) = 0; CALL convert(IInspectable*, INT32, IInspectable**) = 0; CALL convert2(IInspectable*, INT32, INT32, IInspectable**) = 0;
    CALL fromBuffer(Buffer*, INT32, INT32, INT32, IInspectable**) = 0; CALL fromBuffer2(Buffer*, INT32, INT32, INT32, INT32, IInspectable**) = 0;
};

} // namespace windows_runtime

namespace {
using namespace windows_runtime;

const IID idInspectable = { 0xaf86e2e0, 0xb12d, 0x4c6a, { 0x9c, 0x5a, 0xd7, 0xaa, 0x65, 0x10, 0x1e, 0x90 } };
const IID idAsyncInfo = { 0x00000036, 0, 0, { 0xc0, 0, 0, 0, 0, 0, 0, 0x46 } };
const IID idPdfStatics = { 0x433a0b5f, 0xc007, 0x4788, { 0x90, 0xf2, 0x08, 0x14, 0x3d, 0x92, 0x25, 0x99 } };
const IID idRenderOptions = { 0x3c98056f, 0xb7cf, 0x4c29, { 0x9a, 0x04, 0x52, 0xd9, 0x02, 0x67, 0xf4, 0x25 } };
const IID idOcrStatics = { 0x5bffa85a, 0x3384, 0x3540, { 0x99, 0x40, 0x69, 0x91, 0x20, 0xd4, 0x28, 0xa8 } };
const IID idBitmapStatics = { 0xdf0385db, 0x672f, 0x4a9d, { 0x80, 0x6e, 0xc2, 0x44, 0x2f, 0x34, 0x3e, 0x86 } };
const IID idBuffer = { 0x905a0fe0, 0xbc53, 0x11df, { 0x8c, 0x49, 0x00, 0x1e, 0x4f, 0xc6, 0x86, 0xda } };
const IID idBufferBytes = { 0x905a0fef, 0xbc53, 0x11df, { 0x8c, 0x49, 0x00, 0x1e, 0x4f, 0xc6, 0x86, 0xda } };
const IID idRandomStream = { 0x905a0fe1, 0xbc53, 0x11df, { 0x8c, 0x49, 0x00, 0x1e, 0x4f, 0xc6, 0x86, 0xda } };
const IID idAgile = { 0x94ea2b94, 0xe9cc, 0x49e0, { 0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90 } };

template <class T> struct Ptr {
    T* p = nullptr;
    Ptr() = default;
    explicit Ptr(T* q) : p(q) {}
    Ptr(const Ptr& o) : p(o.p) { if (p) p->AddRef(); }
    Ptr& operator=(Ptr o) { std::swap(p, o.p); return *this; }
    ~Ptr() { if (p) p->Release(); }
    T* operator->() const { return p; }
    T** out() { if (p) { p->Release(); p = nullptr; } return &p; }
    void** any() { return (void**)out(); }
    explicit operator bool() const { return p != nullptr; }
};

/// Functions that older versions of Windows do not have, so the program must not depend on them to start.
struct Runtime {
    HRESULT(WINAPI* factory)(HSTRING, REFIID, void**) = nullptr;
    HRESULT(WINAPI* make)(HSTRING, IInspectable**) = nullptr;
    HRESULT(WINAPI* string)(PCNZWCH, UINT32, HSTRING*) = nullptr;
    HRESULT(WINAPI* drop)(HSTRING) = nullptr;
    PCWSTR(WINAPI* raw)(HSTRING, UINT32*) = nullptr;
    HRESULT(WINAPI* randomOver)(IStream*, INT32, REFIID, void**) = nullptr;
    bool ok = false;
    Runtime() {
        HMODULE base = LoadLibraryW(L"combase.dll"), core = LoadLibraryW(L"shcore.dll");
        if (!base || !core) return;
        auto get = [](HMODULE m, const char* name, auto& f) { f = (std::remove_reference_t<decltype(f)>)(void*)GetProcAddress(m, name); return f != nullptr; };
        ok = get(base, "RoGetActivationFactory", factory) && get(base, "RoActivateInstance", make) && get(base, "WindowsCreateString", string) && get(base, "WindowsDeleteString", drop)
            && get(base, "WindowsGetStringRawBuffer", raw) && get(core, "CreateRandomAccessStreamOverStream", randomOver);
    }
};
const Runtime& rt() { static Runtime r; return r; }

struct Name { HSTRING h = nullptr; explicit Name(const wchar_t* s) { rt().string(s, (UINT32)wcslen(s), &h); } ~Name() { rt().drop(h); } };

void need(HRESULT h, const char* what) {
    if (SUCCEEDED(h)) return;
    char code[16];
    snprintf(code, sizeof code, "%08lX", (unsigned long)h);
    throw Fail(string("Windows could not ") + what + " (" + code + ").");
}

string textOf(HSTRING h) {
    UINT32 n = 0;
    PCWSTR s = rt().raw(h, &n);
    string r = fromUtf16(std::u16string((const char16_t*)s, n));
    rt().drop(h);
    return r;
}

void wait(IInspectable* op, const char* what) {
    Ptr<AsyncInfo> info;
    need(op->QueryInterface(idAsyncInfo, info.any()), what);
    INT32 status = 0;
    for (int i = 0; i < 24000; i++) { need(info->status(&status), what); if (status) break; Sleep(5); }
    if (status == 1) return;
    HRESULT e = E_FAIL;
    info->error(&e);
    need(FAILED(e) ? e : E_FAIL, what);
}

/// Hands the points of a picture to Windows.
struct Bytes : Buffer, BufferBytes {
    vector<uint8_t> data;
    LONG refs = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override {
        if (id == IID_IUnknown || id == idInspectable || id == idBuffer || id == idAgile) *out = static_cast<Buffer*>(this);
        else if (id == idBufferBytes) *out = static_cast<BufferBytes*>(this);
        else { *out = nullptr; return E_NOINTERFACE; }
        InterlockedIncrement(&refs);
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return (ULONG)InterlockedIncrement(&refs); }
    ULONG STDMETHODCALLTYPE Release() override { LONG n = InterlockedDecrement(&refs); if (!n) delete this; return (ULONG)n; }
    HRESULT STDMETHODCALLTYPE GetIids(ULONG* n, IID** ids) override { *n = 0; *ids = nullptr; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetRuntimeClassName(HSTRING* s) override { *s = nullptr; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetTrustLevel(TrustLevel* t) override { *t = BaseTrust; return S_OK; }
    HRESULT STDMETHODCALLTYPE capacity(UINT32* n) override { *n = (UINT32)data.size(); return S_OK; }
    HRESULT STDMETHODCALLTYPE getLength(UINT32* n) override { *n = (UINT32)data.size(); return S_OK; }
    HRESULT STDMETHODCALLTYPE putLength(UINT32) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE bytes(BYTE** p) override { *p = data.data(); return S_OK; }
    virtual ~Bytes() = default;
};

struct Gray { int w = 0, h = 0; vector<uint8_t> points; };

struct Scanner {
    Ptr<OcrStatics> statics;
    Ptr<OcrEngine> engine;
    Ptr<IWICImagingFactory> pictures;
    UINT32 largest = 2600;
    string openPath;
    Ptr<WinPdf> pdf;

    bool start() {
        if (!rt().ok) return false;
        Name name(L"Windows.Media.Ocr.OcrEngine");
        if (FAILED(rt().factory(name.h, idOcrStatics, statics.any()))) return false;
        statics->largest(&largest);
        statics->fromProfile(engine.out());
        if (!engine) {
            // The languages of this person have no recogniser, but English may be there.
            Ptr<Vector> all;
            UINT32 n = 0;
            if (SUCCEEDED(statics->languages(all.out())) && all) all->size(&n);
            for (int pass = 0; pass < 2 && !engine; pass++) for (UINT32 i = 0; i < n && !engine; i++) {
                Ptr<Language> l;
                HSTRING tag = nullptr;
                if (FAILED(all->at(i, l.any())) || FAILED(l->tag(&tag))) continue;
                if (starts(textOf(tag), "en") || pass) statics->fromLanguage(l.p, engine.out());
            }
        }
        if (!engine) return false;
        return SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, pictures.any()));
    }

    /// Any picture as shades of gray, as wide as the recogniser likes it.
    Gray gray(IWICBitmapDecoder* decoder, bool turn) {
        Ptr<IWICBitmapFrameDecode> frame;
        need(decoder->GetFrame(0, frame.out()), "open this picture");
        Ptr<IWICBitmapSource> now(frame.p);
        now->AddRef();
        if (turn) {
            // Phones store how the camera was held.
            Ptr<IWICMetadataQueryReader> meta;
            if (SUCCEEDED(frame->GetMetadataQueryReader(meta.out()))) for (const wchar_t* query : { L"/app1/ifd/{ushort=274}", L"/ifd/{ushort=274}" }) {
                PROPVARIANT v;
                PropVariantInit(&v);
                if (FAILED(meta->GetMetadataByName(query, &v)) || v.vt != VT_UI2) continue;
                WICBitmapTransformOptions how = v.uiVal == 3 ? WICBitmapTransformRotate180 : v.uiVal == 6 ? WICBitmapTransformRotate90 : v.uiVal == 8 ? WICBitmapTransformRotate270 : WICBitmapTransformRotate0;
                Ptr<IWICBitmapFlipRotator> turned;
                Ptr<IWICBitmap> held;
                if (how != WICBitmapTransformRotate0 && SUCCEEDED(pictures->CreateBitmapFromSource(now.p, WICBitmapCacheOnLoad, held.out())) && SUCCEEDED(pictures->CreateBitmapFlipRotator(turned.out())) && SUCCEEDED(turned->Initialize(held.p, how))) { turned->AddRef(); now = Ptr<IWICBitmapSource>(turned.p); }
                break;
            }
        }
        UINT w = 0, h = 0;
        now->GetSize(&w, &h);
        if (!w || !h) throw Fail("This picture is empty.");
        double z = std::min((double)largest / std::max(w, h), w < 1800 || w > 2600 ? 2400.0 / w : 1.0);
        Ptr<IWICBitmapScaler> scaled;
        if (std::fabs(z - 1) > 0.01) {
            need(pictures->CreateBitmapScaler(scaled.out()), "resize this picture");
            need(scaled->Initialize(now.p, std::max(1u, (UINT)(w * z)), std::max(1u, (UINT)(h * z)), WICBitmapInterpolationModeFant), "resize this picture");
            scaled->AddRef();
            now = Ptr<IWICBitmapSource>(scaled.p);
            now->GetSize(&w, &h);
        }
        Ptr<IWICFormatConverter> plain;
        need(pictures->CreateFormatConverter(plain.out()), "convert this picture");
        need(plain->Initialize(now.p, GUID_WICPixelFormat8bppGray, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom), "convert this picture");
        Gray g;
        g.w = (int)w;
        g.h = (int)h;
        g.points.resize((size_t)w * h);
        need(plain->CopyPixels(nullptr, w, (UINT)g.points.size(), g.points.data()), "read this picture");
        return g;
    }

    Gray pagePicture(const string& path, int number) {
        const char* const what = "open the pages of this PDF";
        if (openPath != path) {
            string bytes = readFile(path);
            HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes.size());
            if (!mem) throw std::bad_alloc();
            memcpy(GlobalLock(mem), bytes.data(), bytes.size());
            GlobalUnlock(mem);
            Ptr<IStream> stream;
            need(CreateStreamOnHGlobal(mem, TRUE, stream.out()), what);
            Ptr<IInspectable> random;
            need(rt().randomOver(stream.p, 0, idRandomStream, random.any()), what);
            Name name(L"Windows.Data.Pdf.PdfDocument");
            Ptr<PdfStatics> open;
            need(rt().factory(name.h, idPdfStatics, open.any()), what);
            Ptr<Async> op;
            need(open->loadStream(random.p, op.out()), what);
            wait(op.p, what);
            need(op->results(pdf.any()), what);
            openPath = path;
        }
        Ptr<WinPage> page;
        need(pdf->page((UINT32)number - 1, page.out()), what);
        SizeF size{};
        need(page->size(&size), what);
        double z = std::min(2400.0 / size.w, (double)largest / std::max(size.w, size.h));
        Name name(L"Windows.Data.Pdf.PdfPageRenderOptions");
        Ptr<IInspectable> made;
        need(rt().make(name.h, made.out()), what);
        Ptr<RenderOptions> options;
        need(made->QueryInterface(idRenderOptions, options.any()), what);
        options->putWidth((UINT32)(size.w * z));
        Ptr<IStream> target;
        need(CreateStreamOnHGlobal(nullptr, TRUE, target.out()), what);
        Ptr<IInspectable> random;
        need(rt().randomOver(target.p, 0, idRandomStream, random.any()), what);
        Ptr<Action> op;
        need(page->renderWith(random.p, options.p, op.out()), what);
        wait(op.p, what);
        need(op->results(), what);
        LARGE_INTEGER start{};
        target->Seek(start, STREAM_SEEK_SET, nullptr);
        Ptr<IWICBitmapDecoder> decoder;
        need(pictures->CreateDecoderFromStream(target.p, nullptr, WICDecodeMetadataCacheOnDemand, decoder.out()), what);
        return gray(decoder.p, false);
    }

    Gray picture(const string& path, int number) {
        string head = readFile(path).substr(0, 1024);
        if (has(head, "%PDF")) return pagePicture(path, number);
        std::u16string wide = toUtf16(path);
        Ptr<IWICBitmapDecoder> decoder;
        need(pictures->CreateDecoderFromFilename((const wchar_t*)wide.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, decoder.out()), "open this picture");
        return gray(decoder.p, true);
    }

    vector<Seen> read(const string& path, int number) {
        const char* const what = "read the text of this scan";
        Gray g = picture(path, number);
        vector<Joint> joints = closeCommas(g.points, g.w, g.h);
        Ptr<Bytes> bytes;
        bytes.p = new Bytes();
        bytes->data.resize(g.points.size() * 4);
        for (size_t i = 0; i < g.points.size(); i++) { uint8_t* p = &bytes->data[i * 4]; p[0] = p[1] = p[2] = g.points[i]; p[3] = 255; }
        Name name(L"Windows.Graphics.Imaging.SoftwareBitmap");
        Ptr<BitmapStatics> maker;
        need(rt().factory(name.h, idBitmapStatics, maker.any()), what);
        Ptr<IInspectable> bitmap;
        need(maker->fromBuffer2(bytes.p, 87 /* Bgra8 */, g.w, g.h, 0 /* premultiplied */, bitmap.out()), what);
        Ptr<Async> op;
        need(engine->recognize(bitmap.p, op.out()), what);
        wait(op.p, what);
        Ptr<OcrResult> result;
        need(op->results(result.any()), what);
        Ptr<Vector> lines;
        need(result->lines(lines.out()), what);
        vector<Seen> seen;
        UINT32 n = 0;
        lines->size(&n);
        for (UINT32 i = 0; i < n; i++) {
            Ptr<OcrLine> line;
            Ptr<Vector> words;
            UINT32 m = 0;
            if (FAILED(lines->at(i, line.any())) || FAILED(line->words(words.out()))) continue;
            words->size(&m);
            for (UINT32 j = 0; j < m; j++) {
                Ptr<OcrWord> word;
                RectF r{};
                HSTRING text = nullptr;
                if (FAILED(words->at(j, word.any())) || FAILED(word->box(&r)) || FAILED(word->text(&text))) continue;
                seen.push_back({ fixDigits(textOf(text)), r.x, r.x + r.w, r.y + r.h / 2, r.h });
            }
        }
        seen = joinPieces(std::move(seen), joints);
        straighten(seen);
        return seen;
    }
};

} // namespace

ScanPage windowsScanner() {
    auto s = std::make_shared<Scanner>();
    if (!s->start()) return nullptr;
    return [s](const string& path, int page) { return s->read(path, page); };
}

} // namespace aoc
