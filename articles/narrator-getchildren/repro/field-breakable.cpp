// A text field, drawn by hand, that Windows Narrator reads completely: letters, words, the line, what
// gets selected, what is typed and removed, and the title of the window. One file, no libraries.
//
//   cl /nologo /std:c++20 /EHsc /W4 /DUNICODE /D_UNICODE field.cpp
//
// It is a server-side UI Automation provider: a window (Root) with one part in it (Field), whose text is
// read through ranges (Range). Left, Right, Home, End, Backspace, Ctrl, Shift and Ctrl+A work.
//
// Licence: CC0. Take it.
#define NOMINMAX
#include <windows.h>
#include <ole2.h>
#include <uiautomation.h>
#include <wrl/implements.h>
#include <algorithm>
#include <string>
#pragma comment(lib, "user32")
#pragma comment(lib, "gdi32")
#pragma comment(lib, "ole32")
#pragma comment(lib, "oleaut32")
#pragma comment(lib, "uiautomationcore")
using namespace Microsoft::WRL;
using Classic = RuntimeClassFlags<ClassicCom>;

static bool Broken(const wchar_t* how) { return wcsstr(GetCommandLineW(), how) != nullptr; } // BREAK
static const ULONGLONG begun = GetTickCount64(); // BREAK
template <class... Args> static void Note(const wchar_t* how, Args... args) { if (Broken(L"trace")) { wprintf(L"%llu ", GetTickCount64() - begun); wprintf(how, args...); wprintf(L"\n"); fflush(stdout); } } // BREAK
static const wchar_t* const UNITS[] = {L"Character", L"Format", L"Word", L"Line", L"Paragraph", L"Page", L"Document"}; // BREAK
static const wchar_t* const ENDS[] = {L"Start", L"End"}; // BREAK

// --- The field itself. Everything runs on the thread of the window; see get_ProviderOptions.

static HWND window;
static std::wstring text = L"big old cat";
static int caret = (int)text.size(), anchor = caret; // what is between them is selected
static RECT box = {20, 20, 380, 52};
static HFONT font;
static bool focused; // GetFocus only knows about the thread that asks

static int Length() { return (int)text.size(); }
static int Clamp(int at) { return std::clamp(at, 0, Length()); }

static int XOf(int at) { // where a letter begins, in the window
	HDC dc = GetDC(window);
	HGDIOBJ old = SelectObject(dc, font);
	SIZE s = {};
	GetTextExtentPoint32W(dc, text.c_str(), at, &s);
	SelectObject(dc, old);
	ReleaseDC(window, dc);
	return box.left + 6 + s.cx;
}

static int WordStart(int at) {
	while (at > 0 && text[at - 1] == L' ') at--;
	while (at > 0 && text[at - 1] != L' ') at--;
	return at;
}

static int WordEnd(int at) { // with the space after it
	while (at < Length() && text[at] != L' ') at++;
	while (at < Length() && text[at] == L' ') at++;
	return at;
}

// The unit around a place. This field has one line, one format and one page, so those are all of it.
static void UnitAround(TextUnit unit, int at, int& from, int& to) {
	if (unit == TextUnit_Character) {
		from = at, to = Clamp(at + 1);
	} else if (unit == TextUnit_Word) {
		to = WordEnd(at), from = at < Length() && text[at] != L' ' ? WordStart(at + 1) : WordStart(at);
	} else {
		from = 0, to = Length();
	}
}

// Goes `count` units on, or back if that is negative, and tells how many it could go.
static int Step(TextUnit unit, int& at, int count) {
	int gone = 0, from, to;
	for (; gone < count && at < Length(); gone++) {
		UnitAround(unit, at, from, to);
		at = std::max(to, at + 1);
	}
	for (; gone > count && at > 0; gone--) {
		UnitAround(unit, at, from, to);
		if (from >= at) UnitAround(unit, at - 1, from, to);
		at = std::min(from, at - 1);
	}
	return gone;
}

// --- UI Automation

static HRESULT Give(IUnknown* what, REFIID iid, void** out) { return what->QueryInterface(iid, out); }

static VARIANT Of(long v) { VARIANT x; V_VT(&x) = VT_I4; V_I4(&x) = v; return x; }
static VARIANT Of(bool v) { VARIANT x; V_VT(&x) = VT_BOOL; V_BOOL(&x) = v ? VARIANT_TRUE : VARIANT_FALSE; return x; }
static VARIANT Of(const wchar_t* v) { VARIANT x; V_VT(&x) = VT_BSTR; V_BSTR(&x) = SysAllocString(v); return x; }

static ComPtr<IRawElementProviderFragmentRoot> TheRoot();
static ComPtr<IRawElementProviderFragment> TheField();

// Some of the words, or a place for the caret if `from` and `to` are the same.
class Range : public RuntimeClass<Classic, ITextRangeProvider> {
public:
	int from, to;
	Range(int from, int to) : from(from), to(to) {}

	void Fit() { from = Clamp(from), to = std::max(from, Clamp(to)); } // the text may be shorter by now
	int& End(TextPatternRangeEndpoint e) { return e == TextPatternRangeEndpoint_Start ? from : to; }
	void SetEnd(TextPatternRangeEndpoint e, int at) { // the other one goes along if it is passed
		End(e) = at;
		if (from > to) End(e == TextPatternRangeEndpoint_Start ? TextPatternRangeEndpoint_End : TextPatternRangeEndpoint_Start) = at;
	}
	static Range* Ours(ITextRangeProvider* r) { return static_cast<Range*>(r); } // a client only gets ranges from us

	IFACEMETHODIMP Clone(ITextRangeProvider** out) override {
		Note(L"[%d,%d].Clone()", from, to); // BREAK
		return Make<Range>(from, to).CopyTo(out);
	}
	IFACEMETHODIMP Compare(ITextRangeProvider* r, BOOL* out) override {
		*out = Ours(r)->from == from && Ours(r)->to == to;
		Note(L"[%d,%d].Compare([%d,%d]) = %d", from, to, Ours(r)->from, Ours(r)->to, *out); // BREAK
		return S_OK;
	}
	IFACEMETHODIMP CompareEndpoints(TextPatternRangeEndpoint e, ITextRangeProvider* r, TextPatternRangeEndpoint other, int* out) override {
		*out = End(e) - Ours(r)->End(other);
		Note(L"[%d,%d].CompareEndpoints(%s, [%d,%d], %s) = %d", from, to, ENDS[e], Ours(r)->from, Ours(r)->to, ENDS[other], *out); // BREAK
		return S_OK;
	}
	IFACEMETHODIMP ExpandToEnclosingUnit(TextUnit unit) override {
		Fit();
		int at = from;
		UnitAround(unit, at, from, to);
		Note(L"[%d,..].ExpandToEnclosingUnit(%s) -> [%d,%d]", at, UNITS[unit], from, to); // BREAK
		return S_OK;
	}
	IFACEMETHODIMP FindAttribute(TEXTATTRIBUTEID, VARIANT, BOOL, ITextRangeProvider** out) override { *out = nullptr; return S_OK; }
	IFACEMETHODIMP FindText(BSTR what, BOOL backward, BOOL, ITextRangeProvider** out) override {
		Fit();
		*out = nullptr;
		std::wstring mine = text.substr(from, to - from);
		size_t at = backward ? mine.rfind(what) : mine.find(what);
		if (at == std::wstring::npos) return S_OK;
		return Make<Range>(from + (int)at, from + (int)at + (int)wcslen(what)).CopyTo(out);
	}
	IFACEMETHODIMP GetAttributeValue(TEXTATTRIBUTEID id, VARIANT* out) override {
		VariantInit(out);
		Note(L"[%d,%d].GetAttributeValue(%d)", from, to, id); // BREAK
		if (Broken(L"hidden-unknown") && id == UIA_IsHiddenAttributeId) id = 0; // BREAK
		if (id == UIA_IsReadOnlyAttributeId || id == UIA_IsHiddenAttributeId) {
			*out = Of(false);
			return S_OK;
		}
		V_VT(out) = VT_UNKNOWN; // how to say that we do not know about it
		return UiaGetReservedNotSupportedValue(&V_UNKNOWN(out));
	}
	IFACEMETHODIMP GetBoundingRectangles(SAFEARRAY** out) override { // of each line: x, y, width, height
		Fit();
		Note(L"[%d,%d].GetBoundingRectangles()", from, to); // BREAK
		if (Broken(L"rects-null")) { *out = nullptr; return S_OK; } // BREAK
		*out = SafeArrayCreateVector(VT_R8, 0, from < to ? 4 : 0);
		if (!*out) return E_OUTOFMEMORY;
		if (from < to) {
			POINT p = {XOf(from), box.top};
			ClientToScreen(window, &p);
			double r[4] = {(double)p.x, (double)p.y, (double)(XOf(to) - XOf(from)), (double)(box.bottom - box.top)};
			for (LONG i = 0; i < 4; i++) SafeArrayPutElement(*out, &i, &r[i]);
		}
		return S_OK;
	}
	IFACEMETHODIMP GetEnclosingElement(IRawElementProviderSimple** out) override { return Give(TheField().Get(), IID_PPV_ARGS(out)); }
	IFACEMETHODIMP GetText(int most, BSTR* out) override {
		Fit();
		int n = to - from;
		if (Broken(L"text-null") && !n) { *out = nullptr; return S_OK; } // BREAK
		*out = SysAllocStringLen(text.c_str() + from, most < 0 ? n : std::min(n, most));
		Note(L"[%d,%d].GetText(%d) = \"%s\"", from, to, most, *out); // BREAK
		return *out ? S_OK : E_OUTOFMEMORY;
	}
	IFACEMETHODIMP Move(TextUnit unit, int count, int* out) override {
		Fit();
		Note(L"[%d,%d].Move(%s, %d)", from, to, UNITS[unit], count); // BREAK
		if (from == to) { // a caret stays one
			*out = Step(unit, from, count);
			to = from;
			return S_OK;
		}
		int a, b;
		UnitAround(unit, from, a, b);
		*out = Step(unit, a, count);
		if (a == Length() && *out > 0) { // there is no unit behind the last one
			Step(unit, a, -1);
			--*out;
		}
		UnitAround(unit, a, from, to);
		return S_OK;
	}
	IFACEMETHODIMP MoveEndpointByUnit(TextPatternRangeEndpoint e, TextUnit unit, int count, int* out) override {
		Fit();
		int at = End(e);
		*out = Step(unit, at, count);
		Note(L"[%d,%d].MoveEndpointByUnit(%s, %s, %d) = %d", from, to, ENDS[e], UNITS[unit], count, *out); // BREAK
		SetEnd(e, at);
		return S_OK;
	}
	IFACEMETHODIMP MoveEndpointByRange(TextPatternRangeEndpoint e, ITextRangeProvider* r, TextPatternRangeEndpoint other) override {
		Note(L"[%d,%d].MoveEndpointByRange(%s, [%d,%d], %s)", from, to, ENDS[e], Ours(r)->from, Ours(r)->to, ENDS[other]); // BREAK
		SetEnd(e, Ours(r)->End(other));
		return S_OK;
	}
	IFACEMETHODIMP Select() override;
	IFACEMETHODIMP AddToSelection() override { return UIA_E_INVALIDOPERATION; }
	IFACEMETHODIMP RemoveFromSelection() override { return UIA_E_INVALIDOPERATION; }
	IFACEMETHODIMP ScrollIntoView(BOOL) override { return S_OK; }
	IFACEMETHODIMP GetChildren(SAFEARRAY** out) override {
		// There is nothing but words in this field, so the array is empty. It must be there, though. With
		// NULL and S_OK, Narrator stops without a word and never says the letter that the caret has passed.
		Note(L"[%d,%d].GetChildren() = %s", from, to, Broken(L"children-null") ? L"NULL" : L"an empty array"); // BREAK
		if (Broken(L"children-null")) { *out = nullptr; return S_OK; } // BREAK
		*out = SafeArrayCreateVector(VT_UNKNOWN, 0, 0);
		return *out ? S_OK : E_OUTOFMEMORY;
	}
};

static HRESULT ArrayOf(ComPtr<Range> r, SAFEARRAY** out) {
	*out = SafeArrayCreateVector(VT_UNKNOWN, 0, 1);
	if (!*out) return E_OUTOFMEMORY;
	LONG at = 0;
	return SafeArrayPutElement(*out, &at, static_cast<ITextRangeProvider*>(r.Get()));
}

// What the window and the field have in common.
template <class Self>
struct Common {
	static HRESULT Options(ProviderOptions* out) {
		// ServerSideProvider is 2. With 1, ClientSideProvider, Windows still answers every question, but it
		// drops every event, and UiaRaiseAutomationEvent returns S_OK. UseComThreading brings all calls to
		// the thread of the window. Without it they come from other threads, and this file would need locks.
		*out = ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading;
		if (Broken(L"any-thread")) { *out = ProviderOptions_ServerSideProvider; return S_OK; } // BREAK
		if (Broken(L"client-side")) *out = ProviderOptions_ClientSideProvider | ProviderOptions_UseComThreading; // BREAK
		return S_OK;
	}
};

// WRL only answers for interfaces that are named. Without ChainInterfaces, this class would not know
// ITextProvider, which ITextProvider2 comes from, and nobody would find the Text pattern.
class Field : public RuntimeClass<Classic, IRawElementProviderSimple, IRawElementProviderFragment, ChainInterfaces<ITextProvider2, ITextProvider>, IValueProvider> {
public:
	// --- IRawElementProviderSimple: what it is
	IFACEMETHODIMP get_ProviderOptions(ProviderOptions* out) override { return Common<Field>::Options(out); }
	IFACEMETHODIMP get_HostRawElementProvider(IRawElementProviderSimple** out) override { *out = nullptr; return S_OK; }
	IFACEMETHODIMP GetPatternProvider(PATTERNID id, IUnknown** out) override {
		*out = nullptr;
		if (id == UIA_TextPattern2Id && Broken(L"no-text2")) return S_OK; // BREAK
		if (id == UIA_ValuePatternId && Broken(L"no-value")) return S_OK; // BREAK
		if (id == UIA_TextPatternId || id == UIA_TextPattern2Id) return Give(static_cast<ITextProvider2*>(this), IID_PPV_ARGS(out));
		if (id == UIA_ValuePatternId) return Give(static_cast<IValueProvider*>(this), IID_PPV_ARGS(out));
		return S_OK;
	}
	IFACEMETHODIMP GetPropertyValue(PROPERTYID id, VARIANT* out) override {
		VariantInit(out);
		if (Broken(L"asks-thread") && id == UIA_HasKeyboardFocusPropertyId) { *out = Of(::GetFocus() == window); return S_OK; } // BREAK
		switch (id) {
		case UIA_ControlTypePropertyId: *out = Of(UIA_EditControlTypeId); break;
		case UIA_NamePropertyId: *out = Of(L"Animal"); break;
		case UIA_FrameworkIdPropertyId: *out = Of(L"by hand"); break;
		case UIA_HasKeyboardFocusPropertyId: *out = Of(focused); break;
		case UIA_IsKeyboardFocusablePropertyId:
		case UIA_IsEnabledPropertyId:
		case UIA_IsControlElementPropertyId:
		case UIA_IsContentElementPropertyId: *out = Of(true); break;
		}
		return S_OK;
	}
	// --- IRawElementProviderFragment: where it is
	IFACEMETHODIMP Navigate(NavigateDirection way, IRawElementProviderFragment** out) override {
		*out = nullptr;
		return way == NavigateDirection_Parent ? Give(TheRoot().Get(), IID_PPV_ARGS(out)) : S_OK;
	}
	IFACEMETHODIMP GetRuntimeId(SAFEARRAY** out) override {
		int id[] = {UiaAppendRuntimeId, 1};
		*out = SafeArrayCreateVector(VT_I4, 0, 2);
		for (LONG i = 0; i < 2; i++) SafeArrayPutElement(*out, &i, &id[i]);
		return S_OK;
	}
	IFACEMETHODIMP get_BoundingRectangle(UiaRect* out) override {
		POINT p = {box.left, box.top};
		ClientToScreen(window, &p);
		*out = {(double)p.x, (double)p.y, (double)(box.right - box.left), (double)(box.bottom - box.top)};
		return S_OK;
	}
	IFACEMETHODIMP GetEmbeddedFragmentRoots(SAFEARRAY** out) override { *out = nullptr; return S_OK; }
	IFACEMETHODIMP SetFocus() override { ::SetFocus(window); return S_OK; }
	IFACEMETHODIMP get_FragmentRoot(IRawElementProviderFragmentRoot** out) override { return TheRoot().CopyTo(out); }
	// --- ITextProvider2: its text
	IFACEMETHODIMP GetSelection(SAFEARRAY** out) override {
		Note(L"field.GetSelection() = [%d,%d]", std::min(caret, anchor), std::max(caret, anchor)); // BREAK
		return ArrayOf(Make<Range>(std::min(caret, anchor), std::max(caret, anchor)), out);
	}
	IFACEMETHODIMP GetVisibleRanges(SAFEARRAY** out) override { return ArrayOf(Make<Range>(0, Length()), out); }
	IFACEMETHODIMP RangeFromChild(IRawElementProviderSimple*, ITextRangeProvider** out) override { *out = nullptr; return E_INVALIDARG; }
	IFACEMETHODIMP RangeFromPoint(UiaPoint at, ITextRangeProvider** out) override {
		POINT p = {(LONG)at.x, (LONG)at.y};
		ScreenToClient(window, &p);
		int i = 0;
		while (i < Length() && XOf(i + 1) <= p.x) i++;
		return Make<Range>(i, i).CopyTo(out);
	}
	IFACEMETHODIMP get_DocumentRange(ITextRangeProvider** out) override { return Make<Range>(0, Length()).CopyTo(out); }
	IFACEMETHODIMP get_SupportedTextSelection(SupportedTextSelection* out) override { *out = SupportedTextSelection_Single; return S_OK; }
	IFACEMETHODIMP RangeFromAnnotation(IRawElementProviderSimple*, ITextRangeProvider** out) override { *out = nullptr; return E_INVALIDARG; }
	IFACEMETHODIMP GetCaretRange(BOOL* active, ITextRangeProvider** out) override {
		*active = focused;
		Note(L"field.GetCaretRange() = [%d,%d]", caret, caret); // BREAK
		return Make<Range>(caret, caret).CopyTo(out);
	}
	// --- IValueProvider: all of it at once
	IFACEMETHODIMP SetValue(LPCWSTR to) override;
	IFACEMETHODIMP get_Value(BSTR* out) override { *out = SysAllocString(text.c_str()); return *out ? S_OK : E_OUTOFMEMORY; }
	IFACEMETHODIMP get_IsReadOnly(BOOL* out) override { *out = FALSE; return S_OK; }
};

class Root : public RuntimeClass<Classic, IRawElementProviderSimple, IRawElementProviderFragment, IRawElementProviderFragmentRoot> {
public:
	IFACEMETHODIMP get_ProviderOptions(ProviderOptions* out) override { return Common<Root>::Options(out); }
	IFACEMETHODIMP get_HostRawElementProvider(IRawElementProviderSimple** out) override { return UiaHostProviderFromHwnd(window, out); }
	IFACEMETHODIMP GetPatternProvider(PATTERNID, IUnknown** out) override { *out = nullptr; return S_OK; }
	IFACEMETHODIMP GetPropertyValue(PROPERTYID id, VARIANT* out) override {
		// Windows knows the title and the type of the window by itself, so this is only to be sure.
		VariantInit(out);
		if (Broken(L"nameless-window")) return S_OK; // BREAK
		if (id == UIA_ControlTypePropertyId) *out = Of(UIA_WindowControlTypeId);
		if (id == UIA_NamePropertyId) *out = Of(L"Field by hand");
		return S_OK;
	}
	IFACEMETHODIMP Navigate(NavigateDirection way, IRawElementProviderFragment** out) override {
		*out = nullptr; // Windows knows what is around the window
		return way == NavigateDirection_FirstChild || way == NavigateDirection_LastChild ? TheField().CopyTo(out) : S_OK;
	}
	IFACEMETHODIMP GetRuntimeId(SAFEARRAY** out) override { *out = nullptr; return S_OK; }
	IFACEMETHODIMP get_BoundingRectangle(UiaRect* out) override { *out = {}; return S_OK; }
	IFACEMETHODIMP GetEmbeddedFragmentRoots(SAFEARRAY** out) override { *out = nullptr; return S_OK; }
	IFACEMETHODIMP SetFocus() override { return S_OK; }
	IFACEMETHODIMP get_FragmentRoot(IRawElementProviderFragmentRoot** out) override { return Give(static_cast<IRawElementProviderFragmentRoot*>(this), IID_PPV_ARGS(out)); }
	IFACEMETHODIMP ElementProviderFromPoint(double x, double y, IRawElementProviderFragment** out) override {
		POINT p = {(LONG)x, (LONG)y};
		ScreenToClient(window, &p);
		*out = nullptr;
		return PtInRect(&box, p) ? TheField().CopyTo(out) : S_OK;
	}
	IFACEMETHODIMP GetFocus(IRawElementProviderFragment** out) override { return TheField().CopyTo(out); }
};

static ComPtr<Root> root;
static ComPtr<Field> field;
static ComPtr<IRawElementProviderFragmentRoot> TheRoot() {
	if (Broken(L"new-objects")) return Make<Root>(); // BREAK
	return root;
}
static ComPtr<IRawElementProviderFragment> TheField() {
	if (Broken(L"new-objects")) return Make<Field>(); // BREAK
	return field;
}

static void Tell(EVENTID event) {
	if (Broken(L"no-selection-event") && event == UIA_Text_TextSelectionChangedEventId) return; // BREAK
	if (Broken(L"no-text-event") && event == UIA_Text_TextChangedEventId) return; // BREAK
	if (Broken(L"no-focus-event") && event == UIA_AutomationFocusChangedEventId) return; // BREAK
	Note(L"-- event %d", event); // BREAK
	if (!UiaClientsAreListening()) return;
	ComPtr<IRawElementProviderSimple> what;
	TheField().As(&what);
	if (Broken(L"print")) { HRESULT hr = UiaRaiseAutomationEvent(what.Get(), event); wprintf(L"UiaRaiseAutomationEvent(%d) = 0x%08lx\n", event, hr); fflush(stdout); return; } // BREAK
	UiaRaiseAutomationEvent(what.Get(), event);
}

// --- The keyboard

static void Changed(std::wstring now, int at, int from) {
	bool other = now != text;
	bool moved = other || at != caret || from != anchor;
	text = std::move(now), caret = at, anchor = from;
	InvalidateRect(window, nullptr, TRUE);
	if (other) Tell(UIA_Text_TextChangedEventId);
	if (moved) Tell(UIA_Text_TextSelectionChangedEventId); // this is what Narrator reads letters on
}

static void Replace(const std::wstring& with) {
	int lo = std::min(caret, anchor), hi = std::max(caret, anchor);
	std::wstring now = text.substr(0, lo) + with + text.substr(hi);
	Changed(now, lo + (int)with.size(), lo + (int)with.size());
}

IFACEMETHODIMP Range::Select() { Fit(); Changed(text, to, from); return S_OK; }
IFACEMETHODIMP Field::SetValue(LPCWSTR to) { int n = (int)wcslen(to); Changed(to, n, n); return S_OK; }

static void Key(WPARAM key) {
	bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0;
	int at = caret;
	switch (key) {
	case VK_LEFT: at = ctrl ? WordStart(caret) : Clamp(caret - 1); break;
	case VK_RIGHT: at = ctrl ? WordEnd(caret) : Clamp(caret + 1); break;
	case VK_HOME: at = 0; break;
	case VK_END: at = Length(); break;
	case 'A': if (ctrl) Changed(text, Length(), 0); return;
	case VK_BACK:
		if (caret == anchor) anchor = Clamp(caret - 1);
		Replace(L"");
		return;
	default: return;
	}
	Changed(text, at, shift ? anchor : at);
}

static LRESULT CALLBACK Proc(HWND w, UINT message, WPARAM wp, LPARAM lp) {
	switch (message) {
	case WM_GETOBJECT:
		if ((LONG)lp == UiaRootObjectId) {
			ComPtr<IRawElementProviderSimple> simple;
			TheRoot().As(&simple);
			return UiaReturnRawElementProvider(w, wp, lp, simple.Get());
		}
		break;
	case WM_KILLFOCUS: focused = false; return 0;
	case WM_SETFOCUS:
		focused = true;
		Tell(UIA_AutomationFocusChangedEventId); // also when the window comes to the front again
		InvalidateRect(w, nullptr, TRUE);
		return 0;
	case WM_KEYDOWN: Key(wp); return 0;
	case WM_CHAR: if (wp >= L' ') Replace(std::wstring(1, (wchar_t)wp)); return 0;
	case WM_PAINT: {
		PAINTSTRUCT ps;
		HDC dc = BeginPaint(w, &ps);
		SelectObject(dc, font);
		SetBkMode(dc, TRANSPARENT);
		Rectangle(dc, box.left, box.top, box.right, box.bottom);
		RECT chosen = {XOf(std::min(caret, anchor)), box.top + 4, XOf(std::max(caret, anchor)), box.bottom - 4};
		FillRect(dc, &chosen, GetSysColorBrush(COLOR_GRADIENTACTIVECAPTION));
		TextOutW(dc, box.left + 6, box.top + 5, text.c_str(), Length());
		RECT bar = {XOf(caret), box.top + 4, XOf(caret) + 2, box.bottom - 4};
		FillRect(dc, &bar, (HBRUSH)GetStockObject(BLACK_BRUSH));
		EndPaint(w, &ps);
		return 0;
	}
	case WM_DESTROY:
		UiaReturnRawElementProvider(w, 0, 0, nullptr); // Windows lets go of the providers
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcW(w, message, wp, lp);
}

int wmain() {
	if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); // UI Automation wants real pixels
	font = CreateFontW(-17, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
	root = Make<Root>();
	field = Make<Field>();
	WNDCLASSW c = {};
	c.lpfnWndProc = Proc, c.hInstance = GetModuleHandleW(nullptr), c.lpszClassName = L"FieldByHand";
	c.hCursor = LoadCursorW(nullptr, IDC_ARROW), c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	RegisterClassW(&c);
	window = CreateWindowW(c.lpszClassName, L"Field by hand", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 420, 120, nullptr, nullptr, c.hInstance, nullptr);
	ShowWindow(window, SW_SHOW);
	MSG m;
	while (GetMessageW(&m, nullptr, 0, 0) > 0) {
		TranslateMessage(&m);
		DispatchMessageW(&m);
	}
	return 0;
}
