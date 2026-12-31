package pl.nawilzacz.app

import android.content.Context
import android.content.res.Configuration
import java.util.Locale

object LocaleHelper {
    const val LANG_SYSTEM = "system"
    const val LANG_EN = "en"
    const val LANG_PL = "pl"

    fun wrap(context: Context): Context {
        val lang = HumidifierPrefs.getLanguage(context)
        if (lang == LANG_SYSTEM) return context
        val locale = Locale(lang)
        val config = Configuration(context.resources.configuration)
        config.setLocale(locale)
        return context.createConfigurationContext(config)
    }
}
