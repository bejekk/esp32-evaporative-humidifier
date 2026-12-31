package pl.nawilzacz.app

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.DashPathEffect
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.Path
import android.graphics.Shader
import android.util.AttributeSet
import android.view.View
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import kotlin.math.ceil
import kotlin.math.floor
import kotlin.math.max
import kotlin.math.min

class HistoryChartView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : View(context, attrs) {

    enum class Mode { HUMIDITY, TEMPERATURE }

    private var mode: Mode = Mode.HUMIDITY
    private var primaryVals: List<Float> = emptyList()
    private var primaryTs: List<Long> = emptyList()
    private var secondaryVals: List<Float> = emptyList()
    private var targetLineValue: Float? = null
    private var primaryColor: Int = Color.parseColor("#4DA3FF")
    private var secondaryColor: Int = Color.parseColor("#3CC47C")
    private val density = resources.displayMetrics.density
    private val timeFmt = SimpleDateFormat("HH:mm", Locale.getDefault())

    private val gridPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#25282E")
        strokeWidth = 1f * density
    }
    private val vTickPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#1E2025")
        strokeWidth = 1f * density
    }
    private val targetPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#554DA3FF")
        strokeWidth = 1.2f * density
        pathEffect = DashPathEffect(floatArrayOf(5f * density, 5f * density), 0f)
    }
    private val linePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = 2.2f * density
        strokeCap = Paint.Cap.ROUND
        strokeJoin = Paint.Join.ROUND
    }
    private val secLinePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = 1.9f * density
        strokeCap = Paint.Cap.ROUND
        strokeJoin = Paint.Join.ROUND
    }
    private val fillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.FILL
    }
    private val labelPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#6E737D")
        textSize = 10f * density
    }
    private val xLabelPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#6E737D")
        textSize = 10f * density
    }
    private val emptyPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#6E737D")
        textSize = 13f * density
        textAlign = Paint.Align.CENTER
    }

    fun setHumidityData(
        primary: List<HistoryPoint>,
        targetHum: Int?,
        secondary: List<HistoryPoint> = emptyList(),
        primaryColorHex: String = "#4DA3FF",
        secondaryColorHex: String = "#3CC47C"
    ) {
        mode = Mode.HUMIDITY
        primaryVals = primary.map { it.humidity.toFloat() }
        primaryTs = primary.map { it.ts }
        secondaryVals = secondary.map { it.humidity.toFloat() }
        targetLineValue = targetHum?.toFloat()
        primaryColor = Color.parseColor(primaryColorHex)
        secondaryColor = Color.parseColor(secondaryColorHex)
        invalidate()
    }

    fun setTemperatureData(
        primary: List<HistoryPoint>,
        secondary: List<HistoryPoint> = emptyList(),
        primaryColorHex: String = "#E5A93C",
        secondaryColorHex: String = "#A78BFA"
    ) {
        mode = Mode.TEMPERATURE
        primaryVals = primary.map { it.tempC }
        primaryTs = primary.map { it.ts }
        secondaryVals = secondary.map { it.tempC }
        targetLineValue = null
        primaryColor = Color.parseColor(primaryColorHex)
        secondaryColor = Color.parseColor(secondaryColorHex)
        invalidate()
    }

    private fun formatTimeLabel(idx: Int, total: Int): String {
        val ts = primaryTs.getOrElse(idx) { 0L }
        if (ts > 1700000000L) {
            return timeFmt.format(Date(ts * 1000L))
        }
        val minsAgo = total - 1 - idx
        return when {
            minsAgo <= 0 -> context.getString(R.string.chart_now)
            minsAgo >= 60 -> "-${minsAgo / 60}h${String.format(Locale.US, "%02d", minsAgo % 60)}"
            else -> "-${minsAgo}m"
        }
    }

    private fun buildSmoothPath(vals: List<Float>, padL: Float, padT: Float, cw: Float, ch: Float, vMin: Float, span: Float): Pair<Path, Path> {
        val n = vals.size
        val xs = FloatArray(n)
        val ys = FloatArray(n)
        for (i in vals.indices) {
            xs[i] = padL + (i.toFloat() / max(1, n - 1)) * cw
            ys[i] = padT + (1f - (vals[i] - vMin) / span) * ch
        }
        val path = Path().apply { moveTo(xs[0], ys[0]) }
        for (i in 1 until n) {
            val midX = (xs[i - 1] + xs[i]) / 2f
            path.cubicTo(midX, ys[i - 1], midX, ys[i], xs[i], ys[i])
        }
        val fillPath = Path(path).apply {
            lineTo(xs.last(), padT + ch)
            lineTo(xs.first(), padT + ch)
            close()
        }
        return path to fillPath
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val w = width.toFloat()
        val h = height.toFloat()
        if (w <= 0f || h <= 0f) return

        val hasPrimary = primaryVals.size >= 2
        val hasSecondary = secondaryVals.size >= 2
        if (!hasPrimary && !hasSecondary) {
            canvas.drawText(context.getString(R.string.chart_collecting), w / 2f, h / 2f + 4f * density, emptyPaint)
            return
        }

        val padL = 40f * density
        val padR = 8f * density
        val padT = 10f * density
        val padB = 22f * density
        val cw = w - padL - padR
        val ch = h - padT - padB

        val allVals = buildList {
            if (hasPrimary) addAll(primaryVals)
            if (hasSecondary) addAll(secondaryVals)
        }
        val rawMin = allVals.min()
        val rawMax = allVals.max()
        val vMin: Float
        val vMax: Float
        if (mode == Mode.HUMIDITY) {
            vMin = max(0f, (floor((rawMin - 4f) / 5.0) * 5.0).toFloat())
            vMax = min(100f, (ceil((rawMax + 4f) / 5.0) * 5.0).toFloat())
        } else {
            val lo = floor((rawMin - 0.5f) * 2.0).toFloat() / 2f
            val hi = ceil((rawMax + 0.5f) * 2.0).toFloat() / 2f
            vMin = lo
            vMax = max(lo + 2f, hi)
        }
        val span = max(1f, vMax - vMin)

        // Horizontal Y grid
        canvas.drawLine(padL, padT, w - padR, padT, gridPaint)
        canvas.drawLine(padL, padT + ch / 2f, w - padR, padT + ch / 2f, gridPaint)
        canvas.drawLine(padL, padT + ch, w - padR, padT + ch, gridPaint)

        fun fmtY(v: Float): String = if (mode == Mode.HUMIDITY) {
            "${v.toInt()}%"
        } else {
            String.format(Locale.US, "%.1f°", v)
        }

        canvas.drawText(fmtY(vMax), 2f * density, padT + 4f * density, labelPaint)
        canvas.drawText(fmtY((vMin + vMax) / 2f), 2f * density, padT + ch / 2f + 4f * density, labelPaint)
        canvas.drawText(fmtY(vMin), 2f * density, padT + ch + 4f * density, labelPaint)

        // X time axis
        val axisCount = if (hasPrimary) primaryVals.size else secondaryVals.size
        val tickIndices = if (axisCount >= 8) {
            listOf(0, (axisCount - 1) / 3, ((axisCount - 1) * 2) / 3, axisCount - 1)
        } else {
            listOf(0, (axisCount - 1) / 2, axisCount - 1).distinct()
        }
        val xLabelY = h - 4f * density
        tickIndices.forEachIndexed { pos, idx ->
            val x = padL + (idx.toFloat() / max(1, axisCount - 1)) * cw
            if (pos > 0 && pos < tickIndices.lastIndex) {
                canvas.drawLine(x, padT, x, padT + ch, vTickPaint)
            }
            xLabelPaint.textAlign = when (pos) {
                0 -> Paint.Align.LEFT
                tickIndices.lastIndex -> Paint.Align.RIGHT
                else -> Paint.Align.CENTER
            }
            canvas.drawText(formatTimeLabel(idx, axisCount), x, xLabelY, xLabelPaint)
        }

        targetLineValue?.let { target ->
            if (target in vMin..vMax) {
                val ty = padT + (1f - (target - vMin) / span) * ch
                canvas.drawLine(padL, ty, w - padR, ty, targetPaint)
            }
        }

        // Secondary series (BME280 in "Both" mode)
        if (hasSecondary) {
            secLinePaint.color = secondaryColor
            val (sPath, _) = buildSmoothPath(secondaryVals, padL, padT, cw, ch, vMin, span)
            canvas.drawPath(sPath, secLinePaint)
        }

        // Primary series
        if (hasPrimary) {
            linePaint.color = primaryColor
            val fillStart = (primaryColor and 0x00FFFFFF) or 0x33000000
            val fillEnd = (primaryColor and 0x00FFFFFF)
            fillPaint.shader = LinearGradient(0f, padT, 0f, padT + ch, fillStart, fillEnd, Shader.TileMode.CLAMP)
            val (pPath, pFill) = buildSmoothPath(primaryVals, padL, padT, cw, ch, vMin, span)
            canvas.drawPath(pFill, fillPaint)
            canvas.drawPath(pPath, linePaint)
        }
    }
}
