// Le miroir de Maven Central tenu par Google passe avant l'original, qui refuse les téléchargements nombreux.
pluginManagement {
    repositories { google(); maven("https://maven-central.storage-download.googleapis.com/maven2"); mavenCentral(); gradlePluginPortal() }
}
dependencyResolutionManagement {
    repositories { google(); maven("https://maven-central.storage-download.googleapis.com/maven2"); mavenCentral() }
}
rootProject.name = "hyper-dimension-hd"
include(":app")
