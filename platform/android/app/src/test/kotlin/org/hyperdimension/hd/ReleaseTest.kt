package org.hyperdimension.hd

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class ReleaseTest {
    private fun json(digest: String) = """{"tag_name":"v0.10","assets":[{"name":"notes.txt","browser_download_url":"n","size":1,"digest":"sha256:00"},
        {"name":"jeu.apk","browser_download_url":"https://exemple/jeu.apk","size":42$digest}]}"""

    @Test fun readsTheApk() {
        val release = Release.read(json(""","digest":"sha256:abcd""""))!!
        assertEquals(listOf("0.10", "https://exemple/jeu.apk", 42L, "abcd"), listOf(release.version, release.url, release.size, release.sha256))
        assertTrue(release.newerThan("0.9") && release.newerThan("0"))
        assertFalse(release.newerThan("0.10") || release.newerThan("0.10.1") || release.newerThan("1.0"))
    }

    @Test fun refusesWhatCannotBeChecked() {
        assertNull(Release.read(json("")))
        assertNull(Release.read(json(""","digest":null""")))
        assertNull(Release.read("""{"tag_name":"v1","assets":[]}"""))
    }
}
