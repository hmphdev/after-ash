plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

android {
    namespace = "com.hmphdev.afterash"
    compileSdk = 35
    ndkVersion = "27.2.12479018"

    defaultConfig {
        applicationId = "com.hmphdev.afterash"
        minSdk = 26
        targetSdk = 35
        versionCode = 1
        versionName = "0.1"

        ndk {
            abiFilters += "arm64-v8a"
        }
        externalNativeBuild {
            cmake {
                arguments += "-DANDROID_STL=c++_static"
            }
        }
    }

    // Use the CI-persisted debug keystore so successive builds install over each other with `adb -r`.
    if (providers.environmentVariable("GITHUB_ACTIONS").orNull == "true") {
        val cachedDebugKey = file("${System.getProperty("user.home")}/.android/debug.keystore")
        if (cachedDebugKey.isFile) signingConfigs.getByName("debug").storeFile = cachedDebugKey
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    sourceSets {
        getByName("main") {
            // Repo-root assets/textures/** -> APK assets/textures/** (AAssetManager).
            assets.srcDir("../../assets")
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    kotlinOptions {
        jvmTarget = "17"
    }
}
