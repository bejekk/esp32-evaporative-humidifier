package pl.nawilzacz.app

import android.content.Context

object HumidifierPrefs {
    private const val PREF_NAME = "nawilzacz_prefs"
    private const val KEY_HOST = "esp_host"
    private const val KEY_LAST_JSON = "last_status_json"
    private const val KEY_LAST_TIME = "last_update_ms"
    private const val KEY_LANGUAGE = "app_language"
    const val DEFAULT_HOST = "humidifier.local"

    private fun prefs(ctx: Context) = ctx.getSharedPreferences(PREF_NAME, Context.MODE_PRIVATE)

    fun getHost(ctx: Context): String {
        return prefs(ctx).getString(KEY_HOST, DEFAULT_HOST)?.trim().orEmpty().ifEmpty { DEFAULT_HOST }
    }

    fun setHost(ctx: Context, host: String) {
        val cleaned = host.trim()
            .removePrefix("http://")
            .removePrefix("https://")
            .trimEnd('/')
            .ifEmpty { DEFAULT_HOST }
        prefs(ctx).edit().putString(KEY_HOST, cleaned).apply()
    }

    fun getLanguage(ctx: Context): String {
        val v = prefs(ctx).getString(KEY_LANGUAGE, LocaleHelper.LANG_SYSTEM) ?: LocaleHelper.LANG_SYSTEM
        return if (v in setOf(LocaleHelper.LANG_SYSTEM, LocaleHelper.LANG_EN, LocaleHelper.LANG_PL)) v else LocaleHelper.LANG_SYSTEM
    }

    fun setLanguage(ctx: Context, lang: String) {
        val clean = if (lang in setOf(LocaleHelper.LANG_SYSTEM, LocaleHelper.LANG_EN, LocaleHelper.LANG_PL)) lang else LocaleHelper.LANG_SYSTEM
        prefs(ctx).edit().putString(KEY_LANGUAGE, clean).apply()
    }

    fun saveLastStatusJson(ctx: Context, json: String) {
        prefs(ctx).edit()
            .putString(KEY_LAST_JSON, json)
            .putLong(KEY_LAST_TIME, System.currentTimeMillis())
            .apply()
    }

    fun loadLastStatus(ctx: Context): HumidifierStatus? {
        val raw = prefs(ctx).getString(KEY_LAST_JSON, null) ?: return null
        return try {
            HumidifierStatus.fromJson(raw)
        } catch (_: Exception) {
            null
        }
    }

    fun getLastUpdateMs(ctx: Context): Long = prefs(ctx).getLong(KEY_LAST_TIME, 0L)
}
