# Aurns R8 / ProGuard kuralları: Maksimum APK küçültme + hızlı açılış + güvenli çalışma
-dontwarn okhttp3.**
-dontwarn okio.**
-dontwarn org.conscrypt.**
-dontwarn org.bouncycastle.**
-dontwarn org.openjsse.**
-dontwarn javax.annotation.**
-dontwarn org.codehaus.mojo.animal_sniffer.**

-keepattributes *Annotation*,Signature,InnerClasses,EnclosingMethod

# Uygulama giriş noktaları ve UI / indirme bileşenleri
-keep public class com.aurns.player.MainActivity { *; }
-keep public class com.aurns.player.service.PlaybackService { *; }
-keep class com.aurns.player.ui.** { *; }
-keep class com.aurns.player.data.** { *; }
-keep class com.aurns.player.downloader.** { *; }
-keep class com.aurns.player.friends.** { *; }

# AndroidX Media3 / ExoPlayer yansıma korumaları
-keep class androidx.media3.exoplayer.** { *; }
-keep class androidx.media3.session.** { *; }
-keep class androidx.media3.datasource.** { *; }
-keepclassmembers class * implements androidx.media3.common.Player$Listener { *; }

# Coroutines & Coil servis yükleyicileri
-keepnames class kotlinx.coroutines.internal.MainDispatcherFactory {}
-keepnames class kotlinx.coroutines.CoroutineExceptionHandler {}
-keepclassmembers class kotlinx.coroutines.** { volatile <fields>; }
-keep class coil.util.** { *; }
