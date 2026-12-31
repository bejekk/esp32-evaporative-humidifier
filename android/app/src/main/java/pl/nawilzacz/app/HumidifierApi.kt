package pl.nawilzacz.app

import android.content.Context
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.io.BufferedReader
import java.io.InputStreamReader
import java.io.OutputStreamWriter
import java.net.HttpURLConnection
import java.net.URL
import java.net.URLEncoder

object HumidifierApi {
    private const val TIMEOUT_MS = 4500

    private fun buildUrl(host: String, path: String): String {
        return "http://$host$path"
    }

    private fun requestRaw(urlStr: String, method: String = "GET", formBody: String? = null): String {
        val conn = (URL(urlStr).openConnection() as HttpURLConnection).apply {
            requestMethod = method
            connectTimeout = TIMEOUT_MS
            readTimeout = TIMEOUT_MS
            useCaches = false
            if (formBody != null) {
                doOutput = true
                setRequestProperty("Content-Type", "application/x-www-form-urlencoded; charset=UTF-8")
            }
        }
        try {
            if (formBody != null) {
                OutputStreamWriter(conn.outputStream, Charsets.UTF_8).use { it.write(formBody) }
            }
            val code = conn.responseCode
            val stream = if (code in 200..299) conn.inputStream else conn.errorStream
            val body = stream?.let { s ->
                BufferedReader(InputStreamReader(s, Charsets.UTF_8)).use { it.readText() }
            } ?: ""
            if (code !in 200..299) {
                throw IllegalStateException("HTTP $code")
            }
            return body
        } finally {
            conn.disconnect()
        }
    }

    suspend fun fetchStatus(ctx: Context): HumidifierStatus = withContext(Dispatchers.IO) {
        val host = HumidifierPrefs.getHost(ctx)
        val raw = requestRaw(buildUrl(host, "/api/status"), "GET")
        val status = HumidifierStatus.fromJson(raw)
        HumidifierPrefs.saveLastStatusJson(ctx, raw)
        status
    }

    suspend fun sendControl(ctx: Context, params: Map<String, Any>): HumidifierStatus = withContext(Dispatchers.IO) {
        val host = HumidifierPrefs.getHost(ctx)
        val encoded = params.entries.joinToString("&") { (k, v) ->
            "${URLEncoder.encode(k, "UTF-8")}=${URLEncoder.encode(v.toString(), "UTF-8")}"
        }
        val raw = requestRaw(buildUrl(host, "/api/control"), "POST", encoded)
        val status = HumidifierStatus.fromJson(raw)
        HumidifierPrefs.saveLastStatusJson(ctx, raw)
        status
    }

    suspend fun triggerPoll(ctx: Context) = withContext(Dispatchers.IO) {
        val host = HumidifierPrefs.getHost(ctx)
        requestRaw(buildUrl(host, "/api/poll"), "POST", "")
    }
}
