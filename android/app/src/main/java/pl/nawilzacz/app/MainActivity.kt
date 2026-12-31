package pl.nawilzacz.app

import android.appwidget.AppWidgetManager
import android.content.ComponentName
import android.content.Context
import android.graphics.Color
import android.os.Bundle
import android.view.HapticFeedbackConstants
import android.view.View
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.RadioButton
import android.widget.RadioGroup
import android.widget.TextView
import android.widget.Toast
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.ContextCompat
import com.google.android.material.slider.Slider
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import pl.nawilzacz.app.databinding.ActivityMainBinding
import java.util.Locale
import kotlin.math.max
import kotlin.math.min

class MainActivity : AppCompatActivity() {

    private lateinit var b: ActivityMainBinding
    private val uiScope = CoroutineScope(Dispatchers.Main)
    private var pollJob: Job? = null
    private var lastStatus: HumidifierStatus? = null
    private var userDragging = false
    private var activeTab = 0
    private var chartSource = "both" // "xiaomi", "bme280", "both"

    override fun attachBaseContext(newBase: Context) {
        super.attachBaseContext(LocaleHelper.wrap(newBase))
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        b = ActivityMainBinding.inflate(layoutInflater)
        setContentView(b.root)

        WidgetUpdateWorker.schedule(this)
        setupControls()
        selectTab(0)

        HumidifierPrefs.loadLastStatus(this)?.let { renderStatus(it) }
    }

    override fun onResume() {
        super.onResume()
        startAutoRefresh()
    }

    override fun onPause() {
        super.onPause()
        pollJob?.cancel()
    }

    private fun startAutoRefresh() {
        pollJob?.cancel()
        pollJob = uiScope.launch {
            while (isActive) {
                refreshNow(showSpinner = false)
                delay(2500)
            }
        }
    }

    private fun tapHaptic(v: View) {
        v.performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP)
    }

    private fun selectTab(idx: Int) {
        activeTab = idx
        b.tabControlView.visibility = if (idx == 0) View.VISIBLE else View.GONE
        b.tabStatsView.visibility = if (idx == 1) View.VISIBLE else View.GONE

        val activeColor = ContextCompat.getColor(this, R.color.text_primary)
        val mutedColor = ContextCompat.getColor(this, R.color.text_tertiary)
        b.navControlIcon.setColorFilter(if (idx == 0) activeColor else mutedColor)
        b.navControlLabel.setTextColor(if (idx == 0) activeColor else mutedColor)
        b.navStatsIcon.setColorFilter(if (idx == 1) activeColor else mutedColor)
        b.navStatsLabel.setTextColor(if (idx == 1) activeColor else mutedColor)
    }

    private fun setupControls() {
        b.swipeRefresh.setColorSchemeColors(ContextCompat.getColor(this, R.color.accent))
        b.swipeRefresh.setProgressBackgroundColorSchemeColor(ContextCompat.getColor(this, R.color.surface_elevated))
        b.swipeRefresh.setOnRefreshListener { refreshNow(showSpinner = true) }

        b.navControl.setOnClickListener { tapHaptic(it); selectTab(0) }
        b.navStats.setOnClickListener { tapHaptic(it); selectTab(1) }

        b.btnPower.setOnClickListener {
            tapHaptic(it)
            val next = !(lastStatus?.power ?: false)
            sendControl(mapOf("power" to if (next) 1 else 0))
        }

        b.btnSettings.setOnClickListener { tapHaptic(it); showSettingsDialog() }

        val triggerPollAction = View.OnClickListener {
            tapHaptic(it)
            b.btnTopRefresh.animate().rotationBy(360f).setDuration(600).start()
            b.btnPollSensor.isEnabled = false
            b.btnPollSensor.text = getString(R.string.status_connecting)
            b.tvSensorAge.text = getString(R.string.status_reading)
            Toast.makeText(this@MainActivity, getString(R.string.toast_refreshing_sensor), Toast.LENGTH_SHORT).show()
            uiScope.launch {
                try {
                    HumidifierApi.triggerPoll(this@MainActivity)
                } catch (_: Exception) {
                    Toast.makeText(this@MainActivity, getString(R.string.toast_no_connection), Toast.LENGTH_SHORT).show()
                }
                delay(700)
                refreshNow(showSpinner = false)
            }
        }
        b.btnTopRefresh.setOnClickListener(triggerPollAction)
        b.btnPollSensor.setOnClickListener(triggerPollAction)
        b.metricSensorCol.setOnClickListener(triggerPollAction)

        // Segmented mode
        b.segAuto.setOnClickListener { tapHaptic(it); sendControl(mapOf("mode" to "auto")) }
        b.segManual.setOnClickListener { tapHaptic(it); sendControl(mapOf("mode" to "manual")) }

        // Target humidity stepper
        b.btnTargetMinus.setOnClickListener {
            tapHaptic(it)
            val cur = lastStatus?.targetHumidity ?: 50
            val next = (cur - 1).coerceIn(30, 80)
            sendControl(mapOf("targetHumidity" to next))
        }
        b.btnTargetPlus.setOnClickListener {
            tapHaptic(it)
            val cur = lastStatus?.targetHumidity ?: 50
            val next = (cur + 1).coerceIn(30, 80)
            sendControl(mapOf("targetHumidity" to next))
        }

        // Hysteresis chips
        b.chipHyst1.setOnClickListener { tapHaptic(it); sendControl(mapOf("hysteresis" to 1)) }
        b.chipHyst2.setOnClickListener { tapHaptic(it); sendControl(mapOf("hysteresis" to 2)) }
        b.chipHyst3.setOnClickListener { tapHaptic(it); sendControl(mapOf("hysteresis" to 3)) }
        b.chipHyst5.setOnClickListener { tapHaptic(it); sendControl(mapOf("hysteresis" to 5)) }

        // Auto fan power chips
        b.chipAuto40.setOnClickListener { tapHaptic(it); sendControl(mapOf("autoPwm" to 40)) }
        b.chipAuto60.setOnClickListener { tapHaptic(it); sendControl(mapOf("autoPwm" to 60)) }
        b.chipAuto80.setOnClickListener { tapHaptic(it); sendControl(mapOf("autoPwm" to 80)) }
        b.chipAuto100.setOnClickListener { tapHaptic(it); sendControl(mapOf("autoPwm" to 100)) }

        // Manual slider & presets
        bindSlider(b.sliderManualPwm, "manualPwm") {
            b.tvManualPwm.text = "${b.sliderManualPwm.value.toInt()}%"
        }
        b.btnPwm0.setOnClickListener { tapHaptic(it); sendControl(mapOf("mode" to "manual", "manualPwm" to 0, "power" to 1)) }
        b.btnPwm30.setOnClickListener { tapHaptic(it); sendControl(mapOf("mode" to "manual", "manualPwm" to 30, "power" to 1)) }
        b.btnPwm60.setOnClickListener { tapHaptic(it); sendControl(mapOf("mode" to "manual", "manualPwm" to 60, "power" to 1)) }
        b.btnPwm100.setOnClickListener { tapHaptic(it); sendControl(mapOf("mode" to "manual", "manualPwm" to 100, "power" to 1)) }

        // Night mode & Timer tiles
        b.tileNight.setOnClickListener {
            tapHaptic(it)
            val next = !(lastStatus?.nightMode ?: false)
            sendControl(mapOf("nightMode" to if (next) 1 else 0))
        }
        b.tileTimer.setOnClickListener {
            tapHaptic(it)
            showTimerDialog()
        }

        // Night max PWM slider in Tab 2
        bindSlider(b.sliderNightMax, "nightMaxPwm") {
            b.tvNightMax.text = "${b.sliderNightMax.value.toInt()}%"
        }

        // Chart source tabs (Xiaomi / BME280 / Both)
        b.chartTabXiaomi.setOnClickListener { tapHaptic(it); chartSource = "xiaomi"; lastStatus?.let { s -> renderCharts(s) } }
        b.chartTabBme.setOnClickListener { tapHaptic(it); chartSource = "bme280"; lastStatus?.let { s -> renderCharts(s) } }
        b.chartTabBoth.setOnClickListener { tapHaptic(it); chartSource = "both"; lastStatus?.let { s -> renderCharts(s) } }

        // Regulation sensor source picker (Auto / Xiaomi / BME280)
        b.chipSrcAuto.setOnClickListener { tapHaptic(it); sendControl(mapOf("sensorSource" to "auto")) }
        b.chipSrcXiaomi.setOnClickListener { tapHaptic(it); sendControl(mapOf("sensorSource" to "xiaomi")) }
        b.chipSrcBme.setOnClickListener { tapHaptic(it); sendControl(mapOf("sensorSource" to "bme280")) }

        // Reset filter
        b.btnResetFilter.setOnClickListener {
            tapHaptic(it)
            AlertDialog.Builder(this)
                .setTitle(getString(R.string.dialog_reset_filter_title))
                .setMessage(getString(R.string.dialog_reset_filter_msg))
                .setPositiveButton(getString(R.string.btn_reset)) { _, _ -> sendControl(mapOf("resetFilter" to 1)) }
                .setNegativeButton(getString(R.string.btn_cancel), null)
                .show()
        }

        b.btnPinWidget.setOnClickListener { tapHaptic(it); requestPinWidget() }
    }

    private fun bindSlider(slider: Slider, paramKey: String, onSlide: () -> Unit) {
        slider.addOnChangeListener { _, _, fromUser ->
            if (fromUser) onSlide()
        }
        slider.addOnSliderTouchListener(object : Slider.OnSliderTouchListener {
            override fun onStartTrackingTouch(s: Slider) {
                userDragging = true
            }
            override fun onStopTrackingTouch(s: Slider) {
                userDragging = false
                sendControl(mapOf(paramKey to s.value.toInt()))
            }
        })
    }

    private fun styleChip(tv: TextView, selected: Boolean) {
        tv.setBackgroundResource(if (selected) R.drawable.bg_chip_selected else R.drawable.bg_stat)
        tv.setTextColor(ContextCompat.getColor(this, if (selected) R.color.accent else R.color.text_secondary))
    }

    private fun refreshNow(showSpinner: Boolean) {
        if (showSpinner) b.swipeRefresh.isRefreshing = true
        uiScope.launch {
            try {
                val status = HumidifierApi.fetchStatus(this@MainActivity)
                renderStatus(status)
                HumidifierWidgetProvider.updateAllWidgets(this@MainActivity, status, offline = false)
            } catch (_: Exception) {
                b.tvConnStatus.text = getString(R.string.status_offline, HumidifierPrefs.getHost(this@MainActivity))
                b.tvConnStatus.setTextColor(ContextCompat.getColor(this@MainActivity, R.color.err))
            } finally {
                b.swipeRefresh.isRefreshing = false
            }
        }
    }

    private fun sendControl(params: Map<String, Any>) {
        uiScope.launch {
            try {
                val status = HumidifierApi.sendControl(this@MainActivity, params)
                renderStatus(status)
                HumidifierWidgetProvider.updateAllWidgets(this@MainActivity, status, offline = false)
            } catch (_: Exception) {
                Toast.makeText(this@MainActivity, getString(R.string.toast_no_connection), Toast.LENGTH_SHORT).show()
            }
        }
    }

    private fun renderStatus(s: HumidifierStatus) {
        lastStatus = s

        b.tvConnStatus.text = getString(R.string.status_wifi, s.ip, s.wifiRssi)
        b.tvConnStatus.setTextColor(ContextCompat.getColor(this, R.color.text_secondary))

        // Power pill
        if (s.power) {
            b.btnPower.setBackgroundResource(R.drawable.bg_pill_active)
            b.btnPower.setTextColor(ContextCompat.getColor(this, R.color.bg))
            b.btnPower.text = getString(R.string.power_on)
        } else {
            b.btnPower.setBackgroundResource(R.drawable.bg_pill)
            b.btnPower.setTextColor(ContextCompat.getColor(this, R.color.text_secondary))
            b.btnPower.text = getString(R.string.power_off)
        }

        // Dial + hero numbers
        b.humidityGauge.setState(
            humidity = s.humidity,
            valid = s.sensorOk,
            autoMode = s.isAuto,
            target = s.targetHumidity,
            hyst = s.hysteresis,
            active = s.autoActive,
            powered = s.power
        )

        val usingBme = s.activeSensor.equals("bme280", ignoreCase = true)
        if (s.sensorOk) {
            b.tvHumidity.text = "${s.humidity}"
            b.tvTemp.text = String.format(Locale.US, "%.1f°C", s.tempC)
            b.tvDew.text = getString(R.string.dew_point, s.dewPointC)
            if (usingBme && s.bmeOk) {
                b.tvBattery.text = getString(R.string.pressure_fmt, s.bmePressureHpa)
                b.tvSensorAge.text = "BME280"
            } else {
                b.tvBattery.text = getString(R.string.bat_fmt, s.batteryPct)
                b.tvSensorAge.text = if (s.bleBusy) getString(R.string.status_reading) else getString(R.string.age_ago, fmtTime(s.sensorAgeSec))
            }
        } else {
            b.tvHumidity.text = "--"
            b.tvTemp.text = "--°C"
            b.tvDew.text = getString(R.string.dew_point_empty)
            b.tvBattery.text = if (s.bmeOk) getString(R.string.pressure_fmt, s.bmePressureHpa) else getString(R.string.status_none)
            b.tvSensorAge.text = if (s.bleBusy) getString(R.string.status_connecting) else getString(R.string.label_sensor)
        }

        // Secondary sensor strip on main tab (when both sensors are present)
        if (!usingBme && s.bmeOk) {
            b.secondarySensorBar.visibility = View.VISIBLE
            b.tvSecondarySensorLabel.text = getString(R.string.label_bme_local)
            b.tvSecondarySensorLabel.setTextColor(ContextCompat.getColor(this, R.color.ok))
            b.tvSecondarySensorValues.text = String.format(
                Locale.US, "%.1f°C · %.0f%% · %.0f hPa", s.bmeTempC, s.bmeHumidity, s.bmePressureHpa
            )
        } else if (usingBme && s.xiaomiOk) {
            b.secondarySensorBar.visibility = View.VISIBLE
            b.tvSecondarySensorLabel.text = getString(R.string.label_xiaomi_room)
            b.tvSecondarySensorLabel.setTextColor(ContextCompat.getColor(this, R.color.accent))
            b.tvSecondarySensorValues.text = String.format(
                Locale.US, "%.1f°C · %d%% · %s", s.xiaomiTempC, s.xiaomiHumidity, getString(R.string.bat_fmt, s.batteryPct)
            )
        } else {
            b.secondarySensorBar.visibility = View.GONE
        }

        // Sensor details in Tab 2
        b.tvBmeDetail.text = when {
            s.bmeOk -> String.format(
                Locale.US, "%.1f°C · %.1f%% · %.1f hPa (%s)",
                s.bmeTempC, s.bmeHumidity, s.bmePressureHpa, s.bmeAddr.ifEmpty { "I2C" }
            )
            s.bmeChipId.equals("0x58", ignoreCase = true) -> getString(R.string.bme_bmp280_detected)
            else -> getString(R.string.bme_not_detected)
        }
        b.tvSensorDetail.text = when {
            s.xiaomiOk -> String.format(
                Locale.US, "%.1f°C · %d%% · %s (%.2fV)",
                s.xiaomiTempC, s.xiaomiHumidity, getString(R.string.bat_fmt, s.batteryPct), s.batteryMv / 1000f
            )
            s.bleBusy -> getString(R.string.xiaomi_connecting)
            else -> getString(R.string.xiaomi_not_connected)
        }

        styleChip(b.chipSrcAuto, s.sensorSource.equals("auto", ignoreCase = true))
        styleChip(b.chipSrcXiaomi, s.sensorSource.equals("xiaomi", ignoreCase = true))
        styleChip(b.chipSrcBme, s.sensorSource.equals("bme280", ignoreCase = true))

        val comfort = when {
            !s.sensorOk -> getString(R.string.comfort_no_reading)
            s.humidity < 40 -> getString(R.string.comfort_dry)
            s.humidity <= 60 -> getString(R.string.comfort_optimal)
            else -> getString(R.string.comfort_humid)
        }
        val work = when {
            !s.power -> getString(R.string.work_off)
            s.isAuto && s.autoActive -> getString(R.string.work_humidifying)
            s.isAuto -> getString(R.string.work_standby)
            s.fanPwm > 0 -> getString(R.string.work_manual)
            else -> getString(R.string.work_stopped)
        }
        b.tvStateSubtitle.text = if (s.sensorOk) "$comfort · $work" else work
        b.tvStateSubtitle.setTextColor(
            ContextCompat.getColor(
                this,
                when {
                    !s.power -> R.color.text_secondary
                    s.isAuto && s.autoActive -> R.color.accent
                    s.sensorOk && s.humidity < 40 -> R.color.warn
                    s.sensorOk && s.humidity <= 60 -> R.color.ok
                    else -> R.color.text_secondary
                }
            )
        )

        b.tvRpm.text = getString(R.string.rpm_fmt, s.fanRpm)
        b.tvPwm.text = if (s.nightMode) getString(R.string.pwm_night_fmt, s.fanPwm) else getString(R.string.pwm_fmt, s.fanPwm)

        b.btnPollSensor.isEnabled = !s.bleBusy
        b.btnPollSensor.text = if (s.bleBusy) getString(R.string.status_connecting) else getString(R.string.btn_poll)

        // Banner
        when {
            s.fanStall -> {
                b.tvBanner.visibility = View.VISIBLE
                b.tvBanner.setTextColor(ContextCompat.getColor(this, R.color.err))
                b.tvBanner.text = getString(R.string.banner_fan_stall)
            }
            s.sensorStale && s.power && s.isAuto -> {
                b.tvBanner.visibility = View.VISIBLE
                b.tvBanner.setTextColor(ContextCompat.getColor(this, R.color.warn))
                b.tvBanner.text = getString(R.string.banner_sensor_stale)
            }
            s.filterHours >= s.filterMaxHours -> {
                b.tvBanner.visibility = View.VISIBLE
                b.tvBanner.setTextColor(ContextCompat.getColor(this, R.color.warn))
                b.tvBanner.text = getString(R.string.banner_filter_due)
            }
            else -> b.tvBanner.visibility = View.GONE
        }

        // Mode segmented control
        if (s.isAuto) {
            b.segAuto.setBackgroundResource(R.drawable.bg_seg_selected)
            b.segAuto.setTextColor(ContextCompat.getColor(this, R.color.text_primary))
            b.segManual.setBackgroundColor(Color.TRANSPARENT)
            b.segManual.setTextColor(ContextCompat.getColor(this, R.color.text_secondary))
        } else {
            b.segManual.setBackgroundResource(R.drawable.bg_seg_selected)
            b.segManual.setTextColor(ContextCompat.getColor(this, R.color.text_primary))
            b.segAuto.setBackgroundColor(Color.TRANSPARENT)
            b.segAuto.setTextColor(ContextCompat.getColor(this, R.color.text_secondary))
        }
        b.panelAuto.visibility = if (s.isAuto) View.VISIBLE else View.GONE
        b.panelManual.visibility = if (!s.isAuto) View.VISIBLE else View.GONE

        // Auto panel values
        b.tvTargetHum.text = "${s.targetHumidity}%"
        b.tvHystVal.text = "±${s.hysteresis}%"
        b.tvHystBounds.text = getString(R.string.hyst_bounds, max(0, s.targetHumidity - s.hysteresis), min(100, s.targetHumidity + s.hysteresis))
        styleChip(b.chipHyst1, s.hysteresis == 1)
        styleChip(b.chipHyst2, s.hysteresis == 2)
        styleChip(b.chipHyst3, s.hysteresis == 3)
        styleChip(b.chipHyst5, s.hysteresis == 5)

        b.tvAutoPwmVal.text = "${s.autoPwm}%"
        styleChip(b.chipAuto40, s.autoPwm in 20..50)
        styleChip(b.chipAuto60, s.autoPwm in 51..70)
        styleChip(b.chipAuto80, s.autoPwm in 71..90)
        styleChip(b.chipAuto100, s.autoPwm > 90)

        // Manual presets
        styleChip(b.btnPwm0, !s.isAuto && s.manualPwm == 0)
        styleChip(b.btnPwm30, !s.isAuto && s.manualPwm == 30)
        styleChip(b.btnPwm60, !s.isAuto && s.manualPwm == 60)
        styleChip(b.btnPwm100, !s.isAuto && s.manualPwm == 100)

        if (!userDragging) {
            b.sliderManualPwm.value = (s.manualPwm.coerceIn(0, 100) / 5 * 5).toFloat()
            b.tvManualPwm.text = "${s.manualPwm}%"
            b.sliderNightMax.value = (s.nightMaxPwm.coerceIn(20, 60) / 5 * 5).toFloat()
            b.tvNightMax.text = "${s.nightMaxPwm}%"
        }

        // Night mode tile
        b.tileNight.setBackgroundResource(if (s.nightMode) R.drawable.bg_tile_night else R.drawable.bg_card)
        b.icNight.setColorFilter(ContextCompat.getColor(this, if (s.nightMode) R.color.night else R.color.text_secondary))
        b.tvNightSub.text = if (s.nightMode) getString(R.string.tile_night_limit, s.nightMaxPwm) else getString(R.string.tile_off)
        b.tvNightSub.setTextColor(ContextCompat.getColor(this, if (s.nightMode) R.color.night else R.color.text_secondary))

        // Timer tile
        val timerOn = s.timerRemainingSec > 0
        b.tileTimer.setBackgroundResource(if (timerOn) R.drawable.bg_tile_active else R.drawable.bg_card)
        b.icTimer.setColorFilter(ContextCompat.getColor(this, if (timerOn) R.color.accent else R.color.text_secondary))
        b.tvTimerSub.text = if (timerOn) fmtTime(s.timerRemainingSec) else getString(R.string.tile_off)
        b.tvTimerSub.setTextColor(ContextCompat.getColor(this, if (timerOn) R.color.accent else R.color.text_secondary))

        // Filter & Separate Dual-Sensor Charts
        b.tvFilter.text = getString(R.string.filter_runtime, s.filterHours, s.filterMaxHours)
        b.progressFilter.progress = min(100, ((s.filterHours / max(1f, s.filterMaxHours)) * 100f).toInt())

        renderCharts(s)
        b.tvFooter.text = getString(R.string.footer_uptime, HumidifierPrefs.getHost(this), fmtTime(s.uptimeSec))
    }

    private fun renderCharts(s: HumidifierStatus) {
        val hasX = s.xiaomiHistory.size >= 2 || s.xiaomiOk
        val hasB = s.bmeHistory.size >= 2 || s.bmeOk
        val bothAvail = hasX && hasB

        b.chartSourceBar.visibility = if (bothAvail) View.VISIBLE else View.GONE

        val effectiveMode = when {
            bothAvail -> chartSource
            hasX -> "xiaomi"
            hasB -> "bme280"
            else -> "xiaomi"
        }

        fun styleChartTab(tv: TextView, selected: Boolean) {
            if (selected) {
                tv.setBackgroundResource(R.drawable.bg_seg_selected)
                tv.setTextColor(ContextCompat.getColor(this, R.color.text_primary))
            } else {
                tv.setBackgroundColor(Color.TRANSPARENT)
                tv.setTextColor(ContextCompat.getColor(this, R.color.text_secondary))
            }
        }
        styleChartTab(b.chartTabXiaomi, effectiveMode == "xiaomi")
        styleChartTab(b.chartTabBme, effectiveMode == "bme280")
        styleChartTab(b.chartTabBoth, effectiveMode == "both")

        val target = if (s.isAuto) s.targetHumidity else null
        when (effectiveMode) {
            "bme280" -> {
                val h = s.bmeHistory
                b.tvHumLegend.visibility = View.GONE
                b.tvTempLegend.visibility = View.GONE
                b.humidityChart.setHumidityData(h, target, primaryColorHex = "#3CC47C")
                b.temperatureChart.setTemperatureData(h, primaryColorHex = "#A78BFA")
                updateChartStats(h, "BME280")
            }
            "both" -> {
                val hx = s.xiaomiHistory
                val hb = s.bmeHistory
                b.tvHumLegend.visibility = View.VISIBLE
                b.tvTempLegend.visibility = View.VISIBLE
                b.humidityChart.setHumidityData(hx, target, secondary = hb)
                b.temperatureChart.setTemperatureData(hx, secondary = hb)
                updateChartStats(if (hx.isNotEmpty()) hx else hb, getString(R.string.chart_tab_both))
            }
            else -> {
                val h = s.xiaomiHistory
                b.tvHumLegend.visibility = View.GONE
                b.tvTempLegend.visibility = View.GONE
                b.humidityChart.setHumidityData(h, target)
                b.temperatureChart.setTemperatureData(h)
                updateChartStats(h, "Xiaomi")
            }
        }
    }

    private fun updateChartStats(h: List<HistoryPoint>, label: String) {
        if (h.isNotEmpty()) {
            val hMin = h.minOf { it.humidity }
            val hMax = h.maxOf { it.humidity }
            val tMin = h.minOf { it.tempC }
            val tMax = h.maxOf { it.tempC }
            b.tvHumStats.text = getString(R.string.chart_stats_hum, label, hMin, hMax)
            b.tvTempStats.text = getString(R.string.chart_stats_temp, tMin, tMax)
        } else {
            b.tvHumStats.text = getString(R.string.chart_stats_hum_empty, label)
            b.tvTempStats.text = getString(R.string.chart_pts, 0)
        }
    }

    private fun showTimerDialog() {
        val labels = arrayOf(
            getString(R.string.timer_off),
            getString(R.string.timer_1h),
            getString(R.string.timer_2h),
            getString(R.string.timer_4h),
            getString(R.string.timer_8h)
        )
        val mins = intArrayOf(0, 60, 120, 240, 480)
        AlertDialog.Builder(this)
            .setTitle(getString(R.string.dialog_timer_title))
            .setItems(labels) { _, which ->
                sendControl(mapOf("timerMin" to mins[which]))
            }
            .show()
    }

    private fun showSettingsDialog() {
        val pad = (20 * resources.displayMetrics.density).toInt()
        val container = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(pad, pad / 2, pad, pad / 3)
        }

        val hostLabel = TextView(this).apply {
            text = getString(R.string.label_esp_host)
            setTextColor(ContextCompat.getColor(this@MainActivity, R.color.text_secondary))
            textSize = 13f
        }
        val input = EditText(this).apply {
            setText(HumidifierPrefs.getHost(this@MainActivity))
            hint = getString(R.string.hint_esp_host)
            setTextColor(ContextCompat.getColor(this@MainActivity, R.color.text_primary))
        }

        val langLabel = TextView(this).apply {
            text = getString(R.string.label_language)
            setTextColor(ContextCompat.getColor(this@MainActivity, R.color.text_secondary))
            textSize = 13f
            setPadding(0, pad / 2, 0, pad / 4)
        }

        val currentLang = HumidifierPrefs.getLanguage(this)
        val rbSystem = RadioButton(this).apply {
            id = View.generateViewId()
            text = getString(R.string.lang_system)
            setTextColor(ContextCompat.getColor(this@MainActivity, R.color.text_primary))
            tag = LocaleHelper.LANG_SYSTEM
        }
        val rbEn = RadioButton(this).apply {
            id = View.generateViewId()
            text = getString(R.string.lang_en)
            setTextColor(ContextCompat.getColor(this@MainActivity, R.color.text_primary))
            tag = LocaleHelper.LANG_EN
        }
        val rbPl = RadioButton(this).apply {
            id = View.generateViewId()
            text = getString(R.string.lang_pl)
            setTextColor(ContextCompat.getColor(this@MainActivity, R.color.text_primary))
            tag = LocaleHelper.LANG_PL
        }

        val radioGroup = RadioGroup(this).apply {
            orientation = RadioGroup.VERTICAL
            addView(rbSystem)
            addView(rbEn)
            addView(rbPl)
            when (currentLang) {
                LocaleHelper.LANG_EN -> check(rbEn.id)
                LocaleHelper.LANG_PL -> check(rbPl.id)
                else -> check(rbSystem.id)
            }
        }

        container.addView(hostLabel)
        container.addView(input)
        container.addView(langLabel)
        container.addView(radioGroup)

        AlertDialog.Builder(this)
            .setTitle(getString(R.string.dialog_settings_title))
            .setView(container)
            .setPositiveButton(getString(R.string.btn_save)) { _, _ ->
                HumidifierPrefs.setHost(this, input.text.toString())
                val selectedLang = when (radioGroup.checkedRadioButtonId) {
                    rbEn.id -> LocaleHelper.LANG_EN
                    rbPl.id -> LocaleHelper.LANG_PL
                    else -> LocaleHelper.LANG_SYSTEM
                }
                val langChanged = selectedLang != currentLang
                if (langChanged) {
                    HumidifierPrefs.setLanguage(this, selectedLang)
                    HumidifierWidgetProvider.updateAllWidgets(this, lastStatus, offline = false)
                    recreate()
                } else {
                    refreshNow(showSpinner = true)
                }
            }
            .setNegativeButton(getString(R.string.btn_cancel), null)
            .show()
    }

    private fun requestPinWidget() {
        val mgr = AppWidgetManager.getInstance(this)
        val provider = ComponentName(this, HumidifierWidgetProvider::class.java)
        if (mgr.isRequestPinAppWidgetSupported) {
            mgr.requestPinAppWidget(provider, null, null)
        } else {
            Toast.makeText(
                this,
                getString(R.string.toast_pin_widget_manual),
                Toast.LENGTH_LONG
            ).show()
        }
    }

    private fun fmtTime(sec: Long): String {
        val s = max(0L, sec)
        val h = s / 3600
        val m = (s % 3600) / 60
        val r = s % 60
        return when {
            h > 0 -> "${h}h ${String.format(Locale.US, "%02d", m)}m"
            m > 0 -> "${m}m"
            else -> "${r}s"
        }
    }
}
