plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.android)
    alias(libs.plugins.kotlin.serialization)
}
android {
    namespace = "com.pedrocamargo.waveod"
    compileSdk = 35
    defaultConfig {
        applicationId = "com.pedrocamargo.waveod"
        minSdk = 33
        targetSdk = 35
        versionCode = 300
        versionName = "0.3.0"
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    kotlinOptions { jvmTarget = "17" }
    sourceSets["main"].assets.srcDir(layout.buildDirectory.dir("generated/web"))
}

val syncWeb = tasks.register<Sync>("syncWeb") {
    from(rootProject.file("../studio/waveod_studio/web"))
    into(layout.buildDirectory.dir("generated/web/web"))
    doFirst {
        check(rootProject.file("../studio/waveod_studio/web/index.html").exists()) {
            "the page is not built: cd studio/ui && npm ci && npm run build"
        }
    }
}
tasks.named("preBuild") { dependsOn(syncWeb) }
dependencies {
    implementation(project(":core"))
    implementation(libs.webkit)
    implementation(libs.serialization.json)
    implementation(libs.coroutines.android)
    testImplementation(libs.junit)
}
