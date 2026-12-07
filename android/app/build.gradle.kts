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

android {
    namespace = "com.pedrocamargo.waveod"
    compileSdk = 35
    defaultConfig {
        applicationId = "com.pedrocamargo.waveod"
        minSdk = 33
        targetSdk = 35
        versionName = waveodVersion
        versionCode = waveodCode
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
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
