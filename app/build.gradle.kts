plugins { alias(libs.plugins.android.application) }

val licenseAssetsDir = layout.buildDirectory.dir("generated/licenseAssets")
val licenseAssets = tasks.register<Sync>("copyLicenseAssets") {
    from(rootProject.file("LICENSE"), rootProject.file("NOTICE"))
    into(licenseAssetsDir)
}
tasks.named("preBuild") { dependsOn(licenseAssets) }

android {
    sourceSets.getByName("debug").res.srcDir("src/dev/res")
    sourceSets.getByName("main").assets.srcDir(licenseAssetsDir.get().asFile)
    namespace = "me.krisomoriso.zombies"
    compileSdk = 37
    ndkVersion = "28.2.13676358"
    // Reuse the local debug certificate when this checkout was built with an isolated Gradle home.
    val localDebugKey = rootProject.file(".gradle/android/debug.keystore")
    if (localDebugKey.exists()) signingConfigs.getByName("debug").storeFile = localDebugKey
    buildTypes {
        getByName("debug") { applicationIdSuffix = ".dev" }
        create("dev") {
            initWith(getByName("release"))
            applicationIdSuffix = ".dev"
            signingConfig = signingConfigs.getByName("debug")
        }
    }
    defaultConfig {
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
        applicationId = "me.krisomoriso.zombies"
        minSdk = 26
        targetSdk = 37
        versionCode = 8
        versionName = "1.6.1"
    }
    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }
}
dependencies {
    testImplementation(libs.junit)
    androidTestImplementation(libs.ext.junit)
    androidTestImplementation(libs.espresso.core)
}
