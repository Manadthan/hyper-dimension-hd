import org.jetbrains.kotlin.gradle.dsl.JvmTarget

plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

val sdl = rootProject.file("../../.tools/src/sdl/android-project/app/src/main/java")
// « -Pabi=arm64-v8a,x86_64 » pour les essais sur un émulateur.
val abis = (project.findProperty("abi") as String? ?: "arm64-v8a").split(",")

// Les dessins de assets/hd et les transformations de mods, contrôlés puis réunis en un paquet que l'application emporte.
val drawings = layout.buildDirectory.dir("generated/dessins")
val packDrawings = tasks.register<Exec>("packDrawings") {
    val project = rootProject.file("../..")
    inputs.dir(File(project, "assets/hd"))
    inputs.dir(File(project, "mods")).ignoreEmptyDirectories()
    inputs.dir(File(project, "tools/sprite_converter")).ignoreEmptyDirectories()
    outputs.dir(drawings)
    environment("PYTHONPATH" to File(project, "tools").path, "PYTHONDONTWRITEBYTECODE" to "1")
    commandLine("python3", "-m", "sprite_converter", "construire", File(project, "assets/hd").path,
        drawings.get().file("dessins.hdpack").asFile.path, "--mods", File(project, "mods").path)
}
tasks.named("preBuild") { dependsOn(packDrawings) }

android {
    namespace = "org.hyperdimension.hd"
    compileSdk = 35
    ndkVersion = "28.2.13676358"
    defaultConfig {
        applicationId = "org.hyperdimension.hd"
        minSdk = 26                                // Android 8, le premier avec AAudio
        targetSdk = 35
        versionCode = 9
        versionName = (project.findProperty("version_essai") as String?) ?: "0.9"
        buildConfigField("String", "UPDATES", "\"" + ((project.findProperty("updates") as String?)
            ?: "https://api.github.com/repos/Manadthan/hyper-dimension-hd/releases/latest") + "\"")
        ndk { abiFilters += abis }
        externalNativeBuild { cmake { targets += listOf("main", "SDL3-shared") } }
    }
    buildFeatures { buildConfig = true }
    externalNativeBuild {
        cmake {
            path = file("../jni/CMakeLists.txt")
            version = "3.31.6"
        }
    }
    sourceSets["main"].assets.srcDir(drawings)
    sourceSets["main"].java.srcDir(sdl)            // classes Java de SDL, dans la même version que sa partie en C
    signingConfigs {
        // Clé d'essai, connue de tous : elle permet de mettre à jour une installation d'essai, sans prouver d'où vient l'APK.
        getByName("debug") { storeFile = rootProject.file("essai.keystore") }
    }
    buildTypes {
        release {
            isMinifyEnabled = false
            signingConfig = signingConfigs.getByName("debug")
        }
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

dependencies { testImplementation("junit:junit:4.13.2"); testImplementation("org.json:json:20250517") }

kotlin { compilerOptions { jvmTarget = JvmTarget.JVM_17 } }
