package pl.nawilzacz.app

import android.app.PendingIntent
import android.appwidget.AppWidgetManager
import android.appwidget.AppWidgetProvider
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.util.Log
import android.widget.RemoteViews
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

class HumidifierWidgetProvider : AppWidgetProvider() {

    override fun onEnabled(context: Context) {
        super.onEnabled(context)
        WidgetUpdateWorker.schedule(context)
    }

    override fun onUpdate(context: Context, appWidgetManager: AppWidgetManager, appWidgetIds: IntArray) {
        WidgetUpdateWorker.schedule(context)
        val cached = HumidifierPrefs.loadLastStatus(context)
        for (id in appWidgetIds) {
            appWidgetManager.updateAppWidget(id, buildRemoteViews(context, cached, offline = false, statusOverride = null))
        }
        val pending = goAsync()
        CoroutineScope(Dispatchers.IO).launch {
            try {
                val fresh = HumidifierApi.fetchStatus(context)
                updateAllWidgets(context, fresh, offline = false)
            } catch (e: Exception) {
                Log.w(TAG, "onUpdate fetch failed: ${e.message}")
                updateAllWidgets(context, cached, offline = true)
            } finally {
                pending.finish()
            }
        }
    }

    override fun onReceive(context: Context, intent: Intent) {
        super.onReceive(context, intent)
        val action = intent.action ?: return
        if (action !in setOf(ACTION_TOGGLE_POWER, ACTION_TOGGLE_MODE, ACTION_TOGGLE_NIGHT, ACTION_REFRESH)) {
            return
        }

        Log.d(TAG, "Widget action received: $action")
        val lctx = LocaleHelper.wrap(context)
        val cached = HumidifierPrefs.loadLastStatus(context)

        // Instant optimistic visual feedback (<5 ms) before network round-trip completes
        val optimistic = when (action) {
            ACTION_TOGGLE_POWER -> cached?.copy(power = !cached.power)
            ACTION_TOGGLE_MODE -> cached?.copy(mode = if (cached.isAuto) "manual" else "auto")
            ACTION_TOGGLE_NIGHT -> cached?.copy(nightMode = !cached.nightMode)
            else -> cached
        }
        val overrideMsg = when (action) {
            ACTION_REFRESH -> lctx.getString(R.string.widget_refreshing)
            else -> lctx.getString(R.string.widget_sending)
        }
        updateAllWidgets(context, optimistic, offline = false, statusOverride = overrideMsg)

        val pending = goAsync()
        CoroutineScope(Dispatchers.IO).launch {
            try {
                val updated = when (action) {
                    ACTION_TOGGLE_POWER -> {
                        val nextPower = !(cached?.power ?: false)
                        HumidifierApi.sendControl(context, mapOf("power" to if (nextPower) 1 else 0))
                    }
                    ACTION_TOGGLE_MODE -> {
                        val nextMode = if (cached?.isAuto == true) "manual" else "auto"
                        HumidifierApi.sendControl(context, mapOf("mode" to nextMode))
                    }
                    ACTION_TOGGLE_NIGHT -> {
                        val nextNight = !(cached?.nightMode ?: false)
                        HumidifierApi.sendControl(context, mapOf("nightMode" to if (nextNight) 1 else 0))
                    }
                    else -> {
                        try { HumidifierApi.triggerPoll(context) } catch (_: Exception) {}
                        HumidifierApi.fetchStatus(context)
                    }
                }
                Log.d(TAG, "Widget action OK: power=${updated.power}, mode=${updated.mode}, night=${updated.nightMode}")
                updateAllWidgets(context, updated, offline = false)
            } catch (e: Exception) {
                Log.w(TAG, "Widget action failed: ${e.message}")
                updateAllWidgets(context, cached, offline = true)
            } finally {
                pending.finish()
            }
        }
    }

    companion object {
        private const val TAG = "HumidifierWidget"
        const val ACTION_TOGGLE_POWER = "pl.nawilzacz.app.ACTION_TOGGLE_POWER"
        const val ACTION_TOGGLE_MODE = "pl.nawilzacz.app.ACTION_TOGGLE_MODE"
        const val ACTION_TOGGLE_NIGHT = "pl.nawilzacz.app.ACTION_TOGGLE_NIGHT"
        const val ACTION_REFRESH = "pl.nawilzacz.app.ACTION_REFRESH"

        fun updateAllWidgets(
            ctx: Context,
            status: HumidifierStatus?,
            offline: Boolean = false,
            statusOverride: String? = null
        ) {
            val mgr = AppWidgetManager.getInstance(ctx)
            val ids = mgr.getAppWidgetIds(ComponentName(ctx, HumidifierWidgetProvider::class.java))
            if (ids.isEmpty()) return
            val views = buildRemoteViews(ctx, status, offline, statusOverride)
            for (id in ids) {
                mgr.updateAppWidget(id, views)
            }
        }

        private fun actionPendingIntent(ctx: Context, action: String, reqCode: Int): PendingIntent {
            val i = Intent(ctx, HumidifierWidgetProvider::class.java).apply { this.action = action }
            return PendingIntent.getBroadcast(
                ctx,
                reqCode,
                i,
                PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
            )
        }

        private fun buildRemoteViews(
            ctx: Context,
            s: HumidifierStatus?,
            offline: Boolean,
            statusOverride: String?
        ): RemoteViews {
            val lctx = LocaleHelper.wrap(ctx)
            val rv = RemoteViews(ctx.packageName, R.layout.widget_humidifier)

            val openAppIntent = Intent(ctx, MainActivity::class.java)
            val openAppPi = PendingIntent.getActivity(
                ctx, 100, openAppIntent,
                PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
            )
            rv.setOnClickPendingIntent(R.id.widgetLeftInfo, openAppPi)

            rv.setOnClickPendingIntent(R.id.widgetBtnPower, actionPendingIntent(ctx, ACTION_TOGGLE_POWER, 101))
            rv.setOnClickPendingIntent(R.id.widgetBtnMode, actionPendingIntent(ctx, ACTION_TOGGLE_MODE, 102))
            rv.setOnClickPendingIntent(R.id.widgetBtnNight, actionPendingIntent(ctx, ACTION_TOGGLE_NIGHT, 103))
            rv.setOnClickPendingIntent(R.id.widgetBtnRefresh, actionPendingIntent(ctx, ACTION_REFRESH, 104))

            if (s != null) {
                rv.setTextViewText(R.id.widgetHum, if (s.sensorOk) "${s.humidity}%" else "--%")
                rv.setTextViewText(R.id.widgetTemp, if (s.sensorOk) String.format(Locale.US, "%.1f°C", s.tempC) else "--°C")

                val stateLabel = statusOverride ?: when {
                    offline -> lctx.getString(R.string.widget_offline)
                    !s.power -> lctx.getString(R.string.power_off)
                    s.isAuto && s.autoActive -> lctx.getString(R.string.widget_humidifying, s.fanRpm, s.fanPwm)
                    s.isAuto -> lctx.getString(R.string.widget_standby, s.targetHumidity, s.hysteresis)
                    else -> lctx.getString(R.string.widget_manual, s.fanRpm, s.fanPwm)
                }
                rv.setTextViewText(R.id.widgetSub, stateLabel)

                rv.setTextViewText(R.id.widgetBtnPower, lctx.getString(if (s.power) R.string.power_on else R.string.power_off))
                rv.setInt(R.id.widgetBtnPower, "setBackgroundResource", if (s.power) R.drawable.bg_widget_btn_on else R.drawable.bg_widget_btn)
                rv.setTextColor(R.id.widgetBtnPower, if (s.power) 0xFF111214.toInt() else 0xFFF4F5F6.toInt())

                rv.setTextViewText(R.id.widgetBtnMode, if (s.isAuto) "Auto ${s.targetHumidity}%" else "PWM ${s.manualPwm}%")
                rv.setInt(R.id.widgetBtnMode, "setBackgroundResource", R.drawable.bg_widget_btn)
                rv.setTextColor(R.id.widgetBtnMode, if (s.isAuto) 0xFF4DA3FF.toInt() else 0xFFF4F5F6.toInt())

                rv.setTextViewText(R.id.widgetBtnNight, lctx.getString(R.string.widget_btn_night))
                rv.setInt(R.id.widgetBtnNight, "setBackgroundResource", if (s.nightMode) R.drawable.bg_widget_btn_night else R.drawable.bg_widget_btn)
                rv.setTextColor(R.id.widgetBtnNight, if (s.nightMode) 0xFFC4B5FD.toInt() else 0xFF9398A1.toInt())
            } else {
                rv.setTextViewText(R.id.widgetHum, "--%")
                rv.setTextViewText(R.id.widgetTemp, "--°C")
                rv.setTextViewText(
                    R.id.widgetSub,
                    statusOverride ?: lctx.getString(if (offline) R.string.widget_no_conn else R.string.widget_tap_refresh)
                )
                rv.setTextViewText(R.id.widgetBtnPower, lctx.getString(R.string.power_off))
                rv.setTextViewText(R.id.widgetBtnNight, lctx.getString(R.string.widget_btn_night))
            }

            val ts = HumidifierPrefs.getLastUpdateMs(ctx)
            val timeStr = if (ts > 0L) SimpleDateFormat("HH:mm", Locale.getDefault()).format(Date(ts)) else "--:--"
            rv.setTextViewText(R.id.widgetTime, timeStr)

            return rv
        }
    }
}
