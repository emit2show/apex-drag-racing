#include "photo_store.h"

#ifdef __ANDROID__
#include "jni_scope.h"
#endif

#include <cstdio>
#include <ctime>
#include <filesystem>

namespace drag {

std::string StorePhoto(const Image& image, bool& ok) {
    char name[64];
    const std::time_t now = std::time(nullptr);
    std::strftime(name, sizeof(name), "apex_%Y%m%d_%H%M%S.png", std::localtime(&now));
    ok = false;
#ifdef __ANDROID__
    int size = 0;
    unsigned char* const png = ExportImageToMemory(image, ".png", &size);
    if (png == nullptr) return "Não consegui fazer a fotografia.";
    const JniScope jni;
    if (jni.Ok()) {
        // The gallery takes pictures from any game without asking since Android 10
        jobject resolver = jni->CallObjectMethod(JniScope::Activity(), jni.Method("android/content/Context", "getContentResolver", "()Landroid/content/ContentResolver;"));
        jobject values = jni->NewObject(jni->FindClass("android/content/ContentValues"), jni.Method("android/content/ContentValues", "<init>", "()V"));
        const jmethodID put = jni.Method("android/content/ContentValues", "put", "(Ljava/lang/String;Ljava/lang/String;)V");
        jni->CallVoidMethod(values, put, jni.Text("_display_name"), jni.Text(name));
        jni->CallVoidMethod(values, put, jni.Text("mime_type"), jni.Text("image/png"));
        jni->CallVoidMethod(values, put, jni.Text("relative_path"), jni.Text("Pictures/Apex Drag Racing"));
        jclass media = jni->FindClass("android/provider/MediaStore$Images$Media");
        jobject where = jni->GetStaticObjectField(media, jni->GetStaticFieldID(media, "EXTERNAL_CONTENT_URI", "Landroid/net/Uri;"));
        jobject uri = jni->CallObjectMethod(resolver, jni.Method("android/content/ContentResolver", "insert", "(Landroid/net/Uri;Landroid/content/ContentValues;)Landroid/net/Uri;"), where, values);
        if (!jni.Failed() && uri != nullptr) {
            jobject out = jni->CallObjectMethod(resolver, jni.Method("android/content/ContentResolver", "openOutputStream", "(Landroid/net/Uri;)Ljava/io/OutputStream;"), uri);
            if (!jni.Failed() && out != nullptr) {
                jbyteArray bytes = jni->NewByteArray(size);
                jni->SetByteArrayRegion(bytes, 0, size, reinterpret_cast<const jbyte*>(png));
                jni->CallVoidMethod(out, jni.Method("java/io/OutputStream", "write", "([B)V"), bytes);
                ok = !jni.Failed();
                jni->CallVoidMethod(out, jni.Method("java/io/OutputStream", "close", "()V"));
            }
        }
    }
    MemFree(png);
    return ok ? "Fotografia guardada na galeria do telemóvel." : "O telemóvel não deixou guardar a fotografia.";
#else
#ifdef __SWITCH__
    const std::string folder = "sdmc:/switch/drag_racing/fotos";
#else
    const std::string folder = "fotos";
#endif
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    const std::string path = folder + "/" + name;
    ok = ExportImage(image, path.c_str());
    return ok ? "Fotografia guardada em " + path : "Não consegui escrever em " + folder;
#endif
}

}  // namespace drag
