#include "platform/win32/internal.h"
#include "core/str.h"
#include <oleacc.h>
#include <atomic>
#include <cstring>

namespace laque {

namespace {

long toMsaaRole(A11yRole role) {
    switch (role) {
    case A11yRole::Window: return ROLE_SYSTEM_WINDOW;
    case A11yRole::Group: return ROLE_SYSTEM_GROUPING;
    case A11yRole::Button: return ROLE_SYSTEM_PUSHBUTTON;
    case A11yRole::CheckBox: return ROLE_SYSTEM_CHECKBUTTON;
    case A11yRole::Toggle: return ROLE_SYSTEM_CHECKBUTTON;
    case A11yRole::Slider: return ROLE_SYSTEM_SLIDER;
    case A11yRole::Text: return ROLE_SYSTEM_STATICTEXT;
    case A11yRole::TextInput: return ROLE_SYSTEM_TEXT;
    case A11yRole::List: return ROLE_SYSTEM_LIST;
    case A11yRole::ListItem: return ROLE_SYSTEM_LISTITEM;
    case A11yRole::Tab: return ROLE_SYSTEM_PAGETAB;
    case A11yRole::Menu: return ROLE_SYSTEM_MENUPOPUP;
    case A11yRole::MenuItem: return ROLE_SYSTEM_MENUITEM;
    case A11yRole::ComboBox: return ROLE_SYSTEM_COMBOBOX;
    case A11yRole::ScrollArea: return ROLE_SYSTEM_CLIENT;
    case A11yRole::ProgressBar: return ROLE_SYSTEM_PROGRESSBAR;
    case A11yRole::Dialog: return ROLE_SYSTEM_DIALOG;
    case A11yRole::None: return ROLE_SYSTEM_CLIENT;
    }
    return ROLE_SYSTEM_CLIENT;
}

BSTR allocBstr(Str s) {
    if (s.empty()) return SysAllocString(L"");
    std::wstring w = utf8ToWide(s);
    return SysAllocStringLen(w.data(), static_cast<UINT>(w.size()));
}

class Win32Accessible final : public IAccessible {
public:
    explicit Win32Accessible(Win32State* st) : m_st(st) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_IDispatch || riid == IID_IAccessible) {
            *ppv = static_cast<IAccessible*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(++m_refs);
    }

    ULONG STDMETHODCALLTYPE Release() override {
        LONG r = --m_refs;
        if (r == 0) delete this;
        return static_cast<ULONG>(r);
    }

    HRESULT STDMETHODCALLTYPE GetTypeInfoCount(UINT* pctinfo) override {
        if (!pctinfo) return E_POINTER;
        *pctinfo = 0;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetTypeInfo(UINT, LCID, ITypeInfo** ppTInfo) override {
        if (!ppTInfo) return E_POINTER;
        *ppTInfo = nullptr;
        return E_NOTIMPL;
    }

    HRESULT STDMETHODCALLTYPE GetIDsOfNames(REFIID, LPOLESTR*, UINT, LCID, DISPID*) override {
        return E_NOTIMPL;
    }

    HRESULT STDMETHODCALLTYPE Invoke(DISPID, REFIID, LCID, WORD, DISPPARAMS*, VARIANT*, EXCEPINFO*, UINT*) override {
        return E_NOTIMPL;
    }

    HRESULT STDMETHODCALLTYPE get_accParent(IDispatch** ppdispParent) override {
        if (!ppdispParent) return E_POINTER;
        *ppdispParent = nullptr;
        return S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE get_accChildCount(long* pcountChildren) override {
        if (!pcountChildren) return E_POINTER;
        *pcountChildren = m_st ? static_cast<long>(m_st->a11yNodes.size()) : 0;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_accChild(VARIANT varChild, IDispatch** ppdispChild) override {
        (void)varChild;
        if (!ppdispChild) return E_POINTER;
        *ppdispChild = nullptr;
        return S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE get_accName(VARIANT varChild, BSTR* pszName) override {
        if (!pszName) return E_POINTER;
        *pszName = nullptr;
        if (!m_st) return E_FAIL;
        if (varChild.vt != VT_I4) return E_INVALIDARG;
        if (varChild.lVal == CHILDID_SELF) {
            wchar_t title[256] = {};
            if (m_st->hwnd) GetWindowTextW(m_st->hwnd, title, 256);
            *pszName = SysAllocString(title);
            return S_OK;
        }
        size_t idx = static_cast<size_t>(varChild.lVal - 1);
        if (varChild.lVal < 1 || idx >= m_st->a11yNodes.size()) return E_INVALIDARG;
        *pszName = allocBstr(m_st->a11yNodes[idx].name);
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_accValue(VARIANT varChild, BSTR* pszValue) override {
        if (!pszValue) return E_POINTER;
        *pszValue = nullptr;
        if (!m_st) return E_FAIL;
        if (varChild.vt != VT_I4 || varChild.lVal < 1) return S_FALSE;
        size_t idx = static_cast<size_t>(varChild.lVal - 1);
        if (idx >= m_st->a11yNodes.size()) return E_INVALIDARG;
        if (m_st->a11yNodes[idx].value.empty()) return S_FALSE;
        *pszValue = allocBstr(m_st->a11yNodes[idx].value);
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_accDescription(VARIANT, BSTR* pszDesc) override {
        if (pszDesc) *pszDesc = nullptr;
        return S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE get_accRole(VARIANT varChild, VARIANT* pvarRole) override {
        if (!pvarRole) return E_POINTER;
        VariantInit(pvarRole);
        if (!m_st) return E_FAIL;
        if (varChild.vt != VT_I4) return E_INVALIDARG;
        pvarRole->vt = VT_I4;
        if (varChild.lVal == CHILDID_SELF) {
            pvarRole->lVal = ROLE_SYSTEM_WINDOW;
            return S_OK;
        }
        size_t idx = static_cast<size_t>(varChild.lVal - 1);
        if (varChild.lVal < 1 || idx >= m_st->a11yNodes.size()) return E_INVALIDARG;
        pvarRole->lVal = toMsaaRole(m_st->a11yNodes[idx].role);
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_accState(VARIANT varChild, VARIANT* pvarState) override {
        if (!pvarState) return E_POINTER;
        VariantInit(pvarState);
        if (!m_st) return E_FAIL;
        if (varChild.vt != VT_I4) return E_INVALIDARG;
        long state = 0;
        if (varChild.lVal == CHILDID_SELF) {
            if (m_st->focused) state |= STATE_SYSTEM_FOCUSED;
        } else {
            size_t idx = static_cast<size_t>(varChild.lVal - 1);
            if (varChild.lVal < 1 || idx >= m_st->a11yNodes.size()) return E_INVALIDARG;
            const auto& n = m_st->a11yNodes[idx];
            state |= STATE_SYSTEM_FOCUSABLE;
            if (n.focused) state |= STATE_SYSTEM_FOCUSED;
            if (n.hasChecked && n.checked) state |= STATE_SYSTEM_CHECKED;
            if (n.disabled) state |= STATE_SYSTEM_UNAVAILABLE;
        }
        pvarState->vt = VT_I4;
        pvarState->lVal = state;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_accHelp(VARIANT, BSTR* pszHelp) override {
        if (pszHelp) *pszHelp = nullptr;
        return S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE get_accHelpTopic(BSTR* pszFile, VARIANT, long* pidTopic) override {
        if (pszFile) *pszFile = nullptr;
        if (pidTopic) *pidTopic = 0;
        return S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE get_accKeyboardShortcut(VARIANT, BSTR* pszKey) override {
        if (pszKey) *pszKey = nullptr;
        return S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE get_accFocus(VARIANT* pvarChild) override {
        if (!pvarChild) return E_POINTER;
        VariantInit(pvarChild);
        if (!m_st) return E_FAIL;
        for (size_t i = 0; i < m_st->a11yNodes.size(); ++i) {
            if (m_st->a11yNodes[i].focused) {
                pvarChild->vt = VT_I4;
                pvarChild->lVal = static_cast<long>(i + 1);
                return S_OK;
            }
        }
        pvarChild->vt = VT_EMPTY;
        return S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE get_accSelection(VARIANT* pvarChildren) override {
        if (pvarChildren) VariantInit(pvarChildren);
        return S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE get_accDefaultAction(VARIANT, BSTR* pszAction) override {
        if (pszAction) *pszAction = nullptr;
        return S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE accSelect(long, VARIANT) override {
        return S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE accLocation(long* pxLeft, long* pyTop, long* pcxWidth, long* pcyHeight, VARIANT varChild) override {
        if (!pxLeft || !pyTop || !pcxWidth || !pcyHeight) return E_POINTER;
        *pxLeft = *pyTop = *pcxWidth = *pcyHeight = 0;
        if (!m_st || !m_st->hwnd) return E_FAIL;
        if (varChild.vt != VT_I4) return E_INVALIDARG;
        if (varChild.lVal == CHILDID_SELF) {
            RECT wr{};
            GetWindowRect(m_st->hwnd, &wr);
            *pxLeft = wr.left;
            *pyTop = wr.top;
            *pcxWidth = wr.right - wr.left;
            *pcyHeight = wr.bottom - wr.top;
            return S_OK;
        }
        size_t idx = static_cast<size_t>(varChild.lVal - 1);
        if (varChild.lVal < 1 || idx >= m_st->a11yNodes.size()) return E_INVALIDARG;
        const Rect& r = m_st->a11yNodes[idx].rect;
        POINT pt{ static_cast<LONG>(r.x * m_st->dpi), static_cast<LONG>(r.y * m_st->dpi) };
        ClientToScreen(m_st->hwnd, &pt);
        *pxLeft = pt.x;
        *pyTop = pt.y;
        *pcxWidth = static_cast<long>(r.w * m_st->dpi);
        *pcyHeight = static_cast<long>(r.h * m_st->dpi);
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE accNavigate(long, VARIANT, VARIANT* pvarEndUpAt) override {
        if (pvarEndUpAt) VariantInit(pvarEndUpAt);
        return S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE accHitTest(long xLeft, long yTop, VARIANT* pvarChild) override {
        if (!pvarChild) return E_POINTER;
        VariantInit(pvarChild);
        if (!m_st || !m_st->hwnd) return E_FAIL;
        POINT pt{ xLeft, yTop };
        ScreenToClient(m_st->hwnd, &pt);
        Vec2 lp{ static_cast<f32>(pt.x) / m_st->dpi, static_cast<f32>(pt.y) / m_st->dpi };
        for (i32 i = static_cast<i32>(m_st->a11yNodes.size()) - 1; i >= 0; --i) {
            if (m_st->a11yNodes[static_cast<size_t>(i)].rect.contains(lp)) {
                pvarChild->vt = VT_I4;
                pvarChild->lVal = static_cast<long>(i + 1);
                return S_OK;
            }
        }
        pvarChild->vt = VT_I4;
        pvarChild->lVal = CHILDID_SELF;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE accDoDefaultAction(VARIANT) override {
        return S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE put_accName(VARIANT, BSTR) override {
        return E_NOTIMPL;
    }

    HRESULT STDMETHODCALLTYPE put_accValue(VARIANT, BSTR) override {
        return E_NOTIMPL;
    }

    void detach() {
        m_st = nullptr;
    }

private:
    Win32State* m_st = nullptr;
    std::atomic<LONG> m_refs{ 1 };
};

}

void updateWin32Accessibility(Win32State& st, Span<const A11yNode> nodes) {
    st.a11yNodes.clear();
    st.a11yNodes.reserve(nodes.count);
    for (u32 i = 0; i < nodes.count; ++i) {
        Win32A11yNode dst{};
        dst.id = nodes[i].id;
        dst.parent = nodes[i].parent;
        dst.rect = nodes[i].rect;
        dst.role = nodes[i].role;
        dst.name.assign(nodes[i].name.data(), nodes[i].name.size());
        dst.value.assign(nodes[i].value.data(), nodes[i].value.size());
        dst.focused = nodes[i].focused;
        dst.checked = nodes[i].checked;
        dst.hasChecked = nodes[i].hasChecked;
        dst.disabled = nodes[i].disabled;
        st.a11yNodes.push_back(std::move(dst));
    }
}

void releaseWin32Accessibility(Win32State& st) {
    if (st.accessible) {
        static_cast<Win32Accessible*>(st.accessible)->detach();
        static_cast<Win32Accessible*>(st.accessible)->Release();
        st.accessible = nullptr;
    }
}

LRESULT handleWin32GetObject(Win32State& st, HWND hwnd, WPARAM wp, LPARAM lp) {
    (void)hwnd;
    if (static_cast<long>(lp) != OBJID_CLIENT) return 0;
    st.a11yRequested = true;
    if (!st.accessible) {
        st.accessible = new Win32Accessible(&st);
    }
    auto* acc = static_cast<Win32Accessible*>(st.accessible);
    return LresultFromObject(IID_IAccessible, wp, static_cast<IAccessible*>(acc));
}

}
