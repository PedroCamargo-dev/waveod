import java.io.File
import java.util.zip.GZIPInputStream

plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.android)
    alias(libs.plugins.kotlin.serialization)
    alias(libs.plugins.compose)
}

// the release's VERSION file is the one source (tools/version.py); the code is X*10000 + Y*100 + Z
val waveodVersion = (rootProject.file("../VERSION").takeIf { it.exists() }?.readText()?.trim()).orEmpty().ifBlank { "0.0.0" }
val waveodCode = waveodVersion.split('.').let {
    (it.getOrNull(0)?.toIntOrNull() ?: 0) * 10000 + (it.getOrNull(1)?.toIntOrNull() ?: 0) * 100 +
        (it.getOrNull(2)?.toIntOrNull() ?: 0)
}

// Android installs an update over the app already there only when both carry the same signing key; with a key of its
// own per build the installer answers "the package conflicts with an existing package by the same name". The release
// workflow decodes `ANDROID_KEYSTORE_BASE64` into a file and points these variables at it; a build without them (a
// developer's phone, a PR) falls back to the debug key.
val releaseKey = System.getenv("ANDROID_KEYSTORE_FILE")?.let { File(it) }?.takeIf { it.isFile }

android {
    namespace = "com.pedrocamargo.waveod"
    compileSdk = 35
    defaultConfig {
        applicationId = "com.pedrocamargo.waveod"
        // Android 11 (API 30). The code needs nothing above API 26 (`canRequestPackageInstalls`); with a higher
        // floor the installer on an older phone answers "There was a problem parsing the package".
        minSdk = 30
        targetSdk = 35
        versionName = waveodVersion
        versionCode = waveodCode
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
    }
    signingConfigs {
        if (releaseKey != null) {
            create("release") {
                storeFile = releaseKey
                storePassword = System.getenv("ANDROID_KEYSTORE_PASSWORD").orEmpty()
                keyAlias = System.getenv("ANDROID_KEY_ALIAS").orEmpty()
                keyPassword = System.getenv("ANDROID_KEY_PASSWORD").orEmpty()
            }
        }
    }
    buildTypes {
        release {
            signingConfig = signingConfigs.findByName("release") ?: signingConfigs.getByName("debug")
            // The x86_64 half of the embedded clang/LLVM toolchain only serves the emulator: on a phone it is dead
            // weight that doubles the download and the space the install needs. The release APK carries arm64-v8a
            // alone; `-PwaveodAbis=x86_64` (or a list) builds the copy for testing on the emulator.
            val abis = (project.findProperty("waveodAbis") as String?)?.split(',')?.map { it.trim() }
                ?: listOf("arm64-v8a")
            ndk { abiFilters += abis }
        }
    }
    packaging {
        jniLibs { useLegacyPackaging = true }
    }
    buildFeatures { compose = true }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    kotlinOptions { jvmTarget = "17" }
    testOptions { unitTests.isReturnDefaultValues = true }
    sourceSets["main"].assets.srcDir(layout.buildDirectory.dir("generated/sdk"))
}

val syncSdk = tasks.register<Sync>("syncSdk") {
    from(rootProject.file("../src/sdk")) { into("sdk") }
    into(layout.buildDirectory.dir("generated/sdk"))
}
tasks.named("preBuild") { dependsOn(syncSdk) }
// the clang/LLVM libraries travel compressed (android/toolchain/prebuilt, GitHub's 100 MB file limit) and are
// unpacked here before packaging; they are ignored by git in src/main/jniLibs
val unpackToolchain = tasks.register("unpackToolchainLibs") {
    val src = rootProject.file("toolchain/prebuilt")
    val out = layout.projectDirectory.dir("src/main/jniLibs")
    val packed = fileTree(src) { include("**/*.so.gz") }
    inputs.files(packed).withPropertyName("packed")
    outputs.files(packed.files.map { out.file("${it.parentFile.name}/${it.name.removeSuffix(".gz")}") })
        .withPropertyName("libs")
    doLast {
        src.walkTopDown().filter { it.isFile && it.name.endsWith(".so.gz") }.forEach { f ->
            val target = out.file("${f.parentFile.name}/${f.name.removeSuffix(".gz")}").asFile
            if (!target.exists() || target.length() == 0L) {
                target.parentFile.mkdirs()
                GZIPInputStream(f.inputStream()).use { input ->
                    target.outputStream().use { input.copyTo(it) }
                }
            }
        }
    }
}
tasks.named("preBuild") { dependsOn(unpackToolchain) }
dependencies {
    implementation(project(":core"))
    androidTestImplementation("androidx.test:runner:1.6.2")
    androidTestImplementation("androidx.test.ext:junit:1.2.1")
    implementation(libs.serialization.json)
    implementation(libs.coroutines.android)
    implementation(platform(libs.compose.bom))
    implementation(libs.compose.ui)
    implementation(libs.compose.ui.tooling.preview)
    implementation(libs.compose.material3)
    implementation(libs.compose.material.icons)
    implementation(libs.activity.compose)
    implementation(libs.lifecycle.runtime.compose)
    debugImplementation(libs.compose.ui.tooling)
    testImplementation(libs.junit)
}
