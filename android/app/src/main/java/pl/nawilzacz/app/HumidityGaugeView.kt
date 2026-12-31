package pl.nawilzacz.app

import android.animation.ValueAnimator
import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.util.AttributeSet
import android.view.View
import android.view.animation.DecelerateInterpolator
import kotlin.math.cos
import kotlin.math.min
import kotlin.math.sin

class HumidityGaugeView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : View(context, attrs) {

    private val density = resources.displayMetrics.density
    private val arcRect = RectF()

    private var displayedHumidity = 0f
    private var sensorValid = false
    private var isAutoMode = true
    private var targetHumidity = 50
    private var hysteresis = 2
    private var isActive = false
    private var isPowered = true
    private var animator: ValueAnimator? = null

    private val startAngle = 145f
    private val sweepTotal = 250f

    private val trackPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#25282E")
        style = Paint.Style.STROKE
        strokeWidth = 10f * density
        strokeCap = Paint.Cap.ROUND
    }

    private val hystBandPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#38FFFFFF")
        style = Paint.Style.STROKE
        strokeWidth = 10f * density
        strokeCap = Paint.Cap.BUTT
    }

    private val progressPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#3CC47C")
        style = Paint.Style.STROKE
        strokeWidth = 10f * density
        strokeCap = Paint.Cap.ROUND
    }

    private val tickPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#F4F5F6")
        style = Paint.Style.FILL
    }

    private val tickOuterPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#111214")
        style = Paint.Style.FILL
    }

    private val scaleTextPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#6E737D")
        textSize = 11f * density
        textAlign = Paint.Align.CENTER
    }

    fun setState(
        humidity: Int,
        valid: Boolean,
        autoMode: Boolean,
        target: Int,
        hyst: Int,
        active: Boolean,
        powered: Boolean
    ) {
        sensorValid = valid
        isAutoMode = autoMode
        targetHumidity = target.coerceIn(0, 100)
        hysteresis = hyst.coerceIn(1, 15)
        isActive = active
        isPowered = powered

        progressPaint.color = when {
            !valid || !powered -> Color.parseColor("#4B5059")
            humidity < 40 -> Color.parseColor("#E5A93C")
            humidity <= 60 -> Color.parseColor("#3CC47C")
            else -> Color.parseColor("#4DA3FF")
        }

        val targetVal = if (valid) humidity.coerceIn(0, 100).toFloat() else 0f
        if (kotlin.math.abs(targetVal - displayedHumidity) > 0.5f) {
            animator?.cancel()
            animator = ValueAnimator.ofFloat(displayedHumidity, targetVal).apply {
                duration = 420
                interpolator = DecelerateInterpolator()
                addUpdateListener {
                    displayedHumidity = it.animatedValue as Float
                    invalidate()
                }
                start()
            }
        } else {
            displayedHumidity = targetVal
            invalidate()
        }
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val w = width.toFloat()
        val h = height.toFloat()
        if (w <= 0f || h <= 0f) return

        // Safe top margin for target dot (7dp radius) and arc stroke width
        val topMargin = 16f * density
        val sideMargin = 32f * density
        val bottomMargin = 22f * density

        // For 145..395 deg arc, bottom endpoints sit at y = cy + r * sin(35 deg) = cy + 0.5736 * r
        val maxRByHeight = (h - topMargin - bottomMargin) / 1.5736f
        val maxRByWidth = (w - sideMargin * 2f) / 2f
        val r = min(maxRByHeight, maxRByWidth).coerceAtLeast(20f * density)

        val cx = w / 2f
        val cy = topMargin + r
        arcRect.set(cx - r, cy - r, cx + r, cy + r)

        // Base matte track
        canvas.drawArc(arcRect, startAngle, sweepTotal, false, trackPaint)

        // Hysteresis target band when AUTO
        if (isAutoMode && isPowered) {
            val lowPct = (targetHumidity - hysteresis).coerceIn(0, 100) / 100f
            val highPct = (targetHumidity + hysteresis).coerceIn(0, 100) / 100f
            val bandStart = startAngle + lowPct * sweepTotal
            val bandSweep = (highPct - lowPct) * sweepTotal
            canvas.drawArc(arcRect, bandStart, bandSweep, false, hystBandPaint)
        }

        // Current humidity arc
        if (sensorValid && displayedHumidity > 0f) {
            val sweep = (displayedHumidity / 100f) * sweepTotal
            canvas.drawArc(arcRect, startAngle, sweep, false, progressPaint)
        }

        // Target dot on arc in AUTO mode
        if (isAutoMode && isPowered) {
            val angleDeg = startAngle + (targetHumidity / 100f) * sweepTotal
            val rad = Math.toRadians(angleDeg.toDouble())
            val tx = cx + (r * cos(rad)).toFloat()
            val ty = cy + (r * sin(rad)).toFloat()
            canvas.drawCircle(tx, ty, 6.5f * density, tickOuterPaint)
            canvas.drawCircle(tx, ty, 4f * density, tickPaint)
        }

        // 0% and 100% labels below arc endpoints
        val a0 = Math.toRadians(startAngle.toDouble())
        val a100 = Math.toRadians((startAngle + sweepTotal).toDouble())
        val yLabel = cy + (r * sin(a0)).toFloat() + 18f * density
        canvas.drawText("0%", cx + (r * cos(a0)).toFloat(), yLabel, scaleTextPaint)
        canvas.drawText("100%", cx + (r * cos(a100)).toFloat(), yLabel, scaleTextPaint)
    }
}
