# The prebuilt native library registers JNI entry points at startup.
-keep,includedescriptorclasses class J.N { native <methods>; }

# Android supplies the WebView provider SPI. The other references are annotations
# from the GN-packaged Play Services libraries and their static-analysis tools.
-dontwarn android.webkit.WebViewFactoryProvider
-dontwarn com.google.android.apps.common.proguard.SideEffectFree
-dontwarn com.google.android.apps.common.proguard.UsedByNative
-dontwarn com.google.android.gms.common.util.VisibleForTesting
-dontwarn org.checkerframework.checker.nullness.qual.RequiresNonNull
-dontwarn org.checkerframework.dataflow.qual.Pure

# AndroidX Startup discovers initializer classes from manifest metadata.
-keep class * implements androidx.startup.Initializer { public <init>(); }
