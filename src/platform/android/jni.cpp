#if defined(__ANDROID__)

#include "platform/android/jni.h"
#include <android/native_activity.h>
#include <jni.h>

namespace laque::ajni {

namespace {

struct EnvGuard {
    JavaVM* vm = nullptr;
    JNIEnv* env = nullptr;
    bool attached = false;

    explicit EnvGuard(ANativeActivity* act) {
        if (!act || !act->vm || !act->clazz) return;
        vm = act->vm;
        if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
            if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK) env = nullptr;
            else attached = true;
        }
    }
    ~EnvGuard() {
        if (attached && vm) vm->DetachCurrentThread();
    }
    explicit operator bool() const { return env != nullptr; }
};

jobject getSystemService(JNIEnv* env, jobject activity, const char* fieldName) {
    jclass actCls = env->GetObjectClass(activity);
    jclass ctxCls = env->FindClass("android/content/Context");
    jfieldID fid = env->GetStaticFieldID(ctxCls, fieldName, "Ljava/lang/String;");
    jobject svcName = env->GetStaticObjectField(ctxCls, fid);
    jmethodID mid = env->GetMethodID(actCls, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;");
    jobject svc = env->CallObjectMethod(activity, mid, svcName);
    env->DeleteLocalRef(svcName);
    env->DeleteLocalRef(ctxCls);
    env->DeleteLocalRef(actCls);
    return svc;
}

}

void setSoftKeyboard(ANativeActivity* activity, bool show) {
    EnvGuard g(activity);
    if (!g) return;
    JNIEnv* env = g.env;
    jobject imm = getSystemService(env, activity->clazz, "INPUT_METHOD_SERVICE");
    if (!imm) return;
    jclass actCls = env->GetObjectClass(activity->clazz);
    jclass immCls = env->GetObjectClass(imm);
    jmethodID getWin = env->GetMethodID(actCls, "getWindow", "()Landroid/view/Window;");
    jobject win = env->CallObjectMethod(activity->clazz, getWin);
    if (win) {
        jclass winCls = env->GetObjectClass(win);
        jmethodID getDecor = env->GetMethodID(winCls, "getDecorView", "()Landroid/view/View;");
        jobject view = env->CallObjectMethod(win, getDecor);
        if (view) {
            if (show) {
                jmethodID m = env->GetMethodID(immCls, "showSoftInput", "(Landroid/view/View;I)Z");
                env->CallBooleanMethod(imm, m, view, 0);
            } else {
                jclass viewCls = env->GetObjectClass(view);
                jmethodID getTok = env->GetMethodID(viewCls, "getWindowToken", "()Landroid/os/IBinder;");
                jobject tok = env->CallObjectMethod(view, getTok);
                jmethodID m = env->GetMethodID(immCls, "hideSoftInputFromWindow", "(Landroid/os/IBinder;I)Z");
                env->CallBooleanMethod(imm, m, tok, 0);
                if (tok) env->DeleteLocalRef(tok);
                env->DeleteLocalRef(viewCls);
            }
            env->DeleteLocalRef(view);
        }
        env->DeleteLocalRef(winCls);
        env->DeleteLocalRef(win);
    }
    env->DeleteLocalRef(immCls);
    env->DeleteLocalRef(actCls);
    env->DeleteLocalRef(imm);
}

bool openUrl(ANativeActivity* activity, Str url) {
    if (url.empty()) return false;
    EnvGuard g(activity);
    if (!g) return false;
    JNIEnv* env = g.env;
    std::string u(url);
    jstring jurl = env->NewStringUTF(u.c_str());
    jclass uriCls = env->FindClass("android/net/Uri");
    jmethodID parseM = env->GetStaticMethodID(uriCls, "parse", "(Ljava/lang/String;)Landroid/net/Uri;");
    jobject uri = env->CallStaticObjectMethod(uriCls, parseM, jurl);
    jclass intentCls = env->FindClass("android/content/Intent");
    jfieldID actionF = env->GetStaticFieldID(intentCls, "ACTION_VIEW", "Ljava/lang/String;");
    jobject action = env->GetStaticObjectField(intentCls, actionF);
    jmethodID ctor = env->GetMethodID(intentCls, "<init>", "(Ljava/lang/String;Landroid/net/Uri;)V");
    jobject intent = env->NewObject(intentCls, ctor, action, uri);
    jclass actCls = env->GetObjectClass(activity->clazz);
    jmethodID startM = env->GetMethodID(actCls, "startActivity", "(Landroid/content/Intent;)V");
    env->CallVoidMethod(activity->clazz, startM, intent);
    bool ok = !env->ExceptionCheck();
    if (!ok) env->ExceptionClear();
    env->DeleteLocalRef(actCls);
    env->DeleteLocalRef(intent);
    env->DeleteLocalRef(action);
    env->DeleteLocalRef(intentCls);
    env->DeleteLocalRef(uri);
    env->DeleteLocalRef(uriCls);
    env->DeleteLocalRef(jurl);
    return ok;
}

std::string getClipboard(ANativeActivity* activity) {
    EnvGuard g(activity);
    if (!g) return {};
    JNIEnv* env = g.env;
    jobject cm = getSystemService(env, activity->clazz, "CLIPBOARD_SERVICE");
    if (!cm) return {};
    std::string out;
    jclass cmCls = env->GetObjectClass(cm);
    jmethodID getClip = env->GetMethodID(cmCls, "getPrimaryClip", "()Landroid/content/ClipData;");
    jobject clip = env->CallObjectMethod(cm, getClip);
    if (clip) {
        jclass clipCls = env->GetObjectClass(clip);
        jmethodID cntM = env->GetMethodID(clipCls, "getItemCount", "()I");
        if (env->CallIntMethod(clip, cntM) > 0) {
            jmethodID getItem = env->GetMethodID(clipCls, "getItemAt", "(I)Landroid/content/ClipData$Item;");
            jobject item = env->CallObjectMethod(clip, getItem, 0);
            if (item) {
                jclass itemCls = env->GetObjectClass(item);
                jmethodID getText = env->GetMethodID(itemCls, "getText", "()Ljava/lang/CharSequence;");
                jobject cs = env->CallObjectMethod(item, getText);
                if (cs) {
                    jclass csCls = env->GetObjectClass(cs);
                    jmethodID toStr = env->GetMethodID(csCls, "toString", "()Ljava/lang/String;");
                    auto js = static_cast<jstring>(env->CallObjectMethod(cs, toStr));
                    if (js) {
                        const char* chars = env->GetStringUTFChars(js, nullptr);
                        if (chars) { out.assign(chars); env->ReleaseStringUTFChars(js, chars); }
                        env->DeleteLocalRef(js);
                    }
                    env->DeleteLocalRef(csCls);
                    env->DeleteLocalRef(cs);
                }
                env->DeleteLocalRef(itemCls);
                env->DeleteLocalRef(item);
            }
        }
        env->DeleteLocalRef(clipCls);
        env->DeleteLocalRef(clip);
    }
    env->DeleteLocalRef(cmCls);
    env->DeleteLocalRef(cm);
    return out;
}

void setClipboard(ANativeActivity* activity, Str text) {
    EnvGuard g(activity);
    if (!g) return;
    JNIEnv* env = g.env;
    jobject cm = getSystemService(env, activity->clazz, "CLIPBOARD_SERVICE");
    if (!cm) return;
    std::string t(text);
    jstring jlbl = env->NewStringUTF("Laque");
    jstring jtxt = env->NewStringUTF(t.c_str());
    jclass clipCls = env->FindClass("android/content/ClipData");
    jmethodID newPlain = env->GetStaticMethodID(clipCls, "newPlainText", "(Ljava/lang/CharSequence;Ljava/lang/CharSequence;)Landroid/content/ClipData;");
    jobject clip = env->CallStaticObjectMethod(clipCls, newPlain, jlbl, jtxt);
    jclass cmCls = env->GetObjectClass(cm);
    jmethodID setClip = env->GetMethodID(cmCls, "setPrimaryClip", "(Landroid/content/ClipData;)V");
    env->CallVoidMethod(cm, setClip, clip);
    env->DeleteLocalRef(cmCls);
    env->DeleteLocalRef(clip);
    env->DeleteLocalRef(clipCls);
    env->DeleteLocalRef(jtxt);
    env->DeleteLocalRef(jlbl);
    env->DeleteLocalRef(cm);
}

}

#endif
