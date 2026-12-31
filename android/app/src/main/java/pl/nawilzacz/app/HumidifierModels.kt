package pl.nawilzacz.app

import org.json.JSONArray
import org.json.JSONObject

data class HistoryPoint(
    val humidity: Int,
    val tempC: Float,
    val ts: Long = 0L
)

data class HumidifierStatus(
    val power: Boolean,
    val mode: String,
    val autoActive: Boolean,
    val targetHumidity: Int,
    val hysteresis: Int,
    val autoPwm: Int,
    val manualPwm: Int,
    val nightMode: Boolean,
    val nightMaxPwm: Int,
    val timerRemainingSec: Long,
    val fanPwm: Int,
    val fanRpm: Int,
    val fanStall: Boolean,
    val sensorSource: String,
    val activeSensor: String,
    val sensorOk: Boolean,
    val sensorStale: Boolean,
    val bleBusy: Boolean,
    val tempC: Float,
    val dewPointC: Float,
    val humidity: Int,
    val batteryMv: Int,
    val batteryPct: Int,
    val sensorAgeSec: Long,
    val xiaomiOk: Boolean,
    val xiaomiTempC: Float,
    val xiaomiHumidity: Int,
    val bmeOk: Boolean,
    val bmeAddr: String,
    val bmeChipId: String,
    val bmeTempC: Float,
    val bmeHumidity: Float,
    val bmePressureHpa: Float,
    val filterHours: Float,
    val filterMaxHours: Float,
    val uptimeSec: Long,
    val wifiRssi: Int,
    val ip: String,
    val history: List<HistoryPoint>,
    val xiaomiHistory: List<HistoryPoint>,
    val bmeHistory: List<HistoryPoint>
) {
    val isAuto: Boolean get() = mode.equals("auto", ignoreCase = true)

    companion object {
        private fun parseHistory(arr: JSONArray?): List<HistoryPoint> {
            val out = mutableListOf<HistoryPoint>()
            if (arr != null) {
                for (i in 0 until arr.length()) {
                    val pt = arr.optJSONArray(i) ?: continue
                    if (pt.length() >= 2) {
                        out.add(HistoryPoint(pt.optInt(0), pt.optDouble(1).toFloat(), pt.optLong(2, 0L)))
                    }
                }
            }
            return out
        }

        fun fromJson(raw: String): HumidifierStatus {
            val j = JSONObject(raw)
            val primaryHist = parseHistory(j.optJSONArray("history"))
            val xHist = if (j.has("xiaomiHistory")) parseHistory(j.optJSONArray("xiaomiHistory")) else primaryHist
            val bHist = parseHistory(j.optJSONArray("bmeHistory"))

            return HumidifierStatus(
                power = j.optBoolean("power", false),
                mode = j.optString("mode", "auto"),
                autoActive = j.optBoolean("autoActive", false),
                targetHumidity = j.optInt("targetHumidity", 50),
                hysteresis = j.optInt("hysteresis", 2),
                autoPwm = j.optInt("autoPwm", 75),
                manualPwm = j.optInt("manualPwm", 50),
                nightMode = j.optBoolean("nightMode", false),
                nightMaxPwm = j.optInt("nightMaxPwm", 35),
                timerRemainingSec = j.optLong("timerRemainingSec", 0L),
                fanPwm = j.optInt("fanPwm", 0),
                fanRpm = j.optInt("fanRpm", 0),
                fanStall = j.optBoolean("fanStall", false),
                sensorSource = j.optString("sensorSource", "auto"),
                activeSensor = j.optString("activeSensor", "xiaomi"),
                sensorOk = j.optBoolean("sensorOk", false),
                sensorStale = j.optBoolean("sensorStale", false),
                bleBusy = j.optBoolean("bleBusy", false),
                tempC = j.optDouble("tempC", 0.0).toFloat(),
                dewPointC = j.optDouble("dewPointC", 0.0).toFloat(),
                humidity = j.optInt("humidity", 0),
                batteryMv = j.optInt("batteryMv", 0),
                batteryPct = j.optInt("batteryPct", 0),
                sensorAgeSec = j.optLong("sensorAgeSec", 0L),
                xiaomiOk = j.optBoolean("xiaomiOk", j.optBoolean("sensorOk", false)),
                xiaomiTempC = j.optDouble("xiaomiTempC", j.optDouble("tempC", 0.0)).toFloat(),
                xiaomiHumidity = j.optInt("xiaomiHumidity", j.optInt("humidity", 0)),
                bmeOk = j.optBoolean("bmeOk", false),
                bmeAddr = j.optString("bmeAddr", ""),
                bmeChipId = j.optString("bmeChipId", ""),
                bmeTempC = j.optDouble("bmeTempC", 0.0).toFloat(),
                bmeHumidity = j.optDouble("bmeHumidity", 0.0).toFloat(),
                bmePressureHpa = j.optDouble("bmePressureHpa", 0.0).toFloat(),
                filterHours = j.optDouble("filterHours", 0.0).toFloat(),
                filterMaxHours = j.optDouble("filterMaxHours", 100.0).toFloat(),
                uptimeSec = j.optLong("uptimeSec", 0L),
                wifiRssi = j.optInt("wifiRssi", 0),
                ip = j.optString("ip", ""),
                history = primaryHist,
                xiaomiHistory = xHist,
                bmeHistory = bHist
            )
        }
    }
}
