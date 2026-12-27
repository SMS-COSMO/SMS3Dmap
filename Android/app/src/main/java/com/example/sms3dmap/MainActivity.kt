package com.example.sms3dmap

import android.view.View
import com.google.androidgamesdk.GameActivity
import android.os.Bundle
import android.view.WindowInsets

import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.text.Html
import android.util.Log
import androidx.activity.result.contract.ActivityResultContracts
import androidx.core.content.FileProvider
import java.io.File
import java.io.FileOutputStream
import java.io.InputStream
import android.view.WindowManager

class MainActivity : GameActivity() {

    // ===== 文件导入：状态与结果缓存 =====
    @Volatile private var importState: Int = 0  // 0=空闲, 1=等待中, 2=完成, 3=已取消
    private val pendingPaths = mutableListOf<String>()  // 待读取的文件路径队列

    // ===== 文件导入：注册选择器 =====
    // 注意：registerForActivityResult 必须在 Activity 创建时注册，
    // 通常作为成员属性初始化，不能在 onCreate 之后动态注册。
    private val importFileLauncher = registerForActivityResult(
        ActivityResultContracts.OpenMultipleDocuments()
    ) { uris: List<Uri> ->
        if (uris.isEmpty()) {
            importState = 3   // 用户取消
            return@registerForActivityResult
        }
        pendingPaths.clear()
        var successCount = 0
        for (uri in uris) {
            val file = copyUriToPrivateStorage(uri)
            if (file != null) {
                pendingPaths.add(file.absolutePath)
                successCount++
            }
        }
        importState = if (successCount > 0) 2 else 3
    }

    companion object {
        init {
            System.loadLibrary("sms3dmap")
        }
    }


    // 声明 native 函数，用于接收键盘高度（像素）
    private external fun updateKeyboardHeight(height: Int)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        // 监听窗口插入（软键盘弹出/收起）
        window.decorView.setOnApplyWindowInsetsListener { _, insets ->
            // 获取 IME（输入法）的高度，单位：像素
            val imeHeight = insets.getInsets(WindowInsets.Type.ime()).bottom
            // 传递给 C++ 层
            updateKeyboardHeight(imeHeight)
            // 必须返回 insets，以便事件继续传递
            insets
        }
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) {
            hideSystemUi()
        }
    }

    private fun hideSystemUi() {
        val decorView = window.decorView
        decorView.systemUiVisibility = (View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                or View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                or View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                or View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                or View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                or View.SYSTEM_UI_FLAG_FULLSCREEN)
    }

    // ===== 剪贴板：写入 =====
    fun copyTextToClipboard(text: String) {
        val clipboard = getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
        val clip = ClipData.newPlainText("SMS3Dmap", text)
        clipboard.setPrimaryClip(clip)
    }

    // ===== 用系统浏览器打开链接（反馈按钮使用）=====
    fun openUrl(url: String) {
        try {
            val intent = Intent(Intent.ACTION_VIEW, android.net.Uri.parse(url))
            intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            startActivity(intent)
        } catch (e: Exception) {
            // 没有可用的浏览器时静默失败，C++ 侧会回退为复制链接
        }
    }

    // ===== 剪贴板：读取（纯文本 + HTML 转纯文本）=====
    fun getTextFromClipboard(): String {
        val clipboard = getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
        val clip = clipboard.primaryClip ?: return ""
        if (clip.itemCount == 0) return ""

        val item = clip.getItemAt(0)

        // 优先纯文本
        item.text?.let { return it.toString() }

        // 回退 HTML
        item.htmlText?.let { html ->
            return Html.fromHtml(html, Html.FROM_HTML_MODE_LEGACY).toString().trim()
        }

        return ""
    }

    // ===== 文件分享 =====
    fun shareFile(filePath: String, mimeType: String = "text/plain") {
        val file = File(filePath)
        if (!file.exists()) return

        val uri = FileProvider.getUriForFile(
            this, "${packageName}.fileprovider", file
        )
        val intent = Intent(Intent.ACTION_SEND).apply {
            type = mimeType
            putExtra(Intent.EXTRA_STREAM, uri)
            addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        }
        startActivity(Intent.createChooser(intent, "分享文件"))
    }

    // ===== 打开文件 =====
    fun openFile(filePath: String, mimeType: String = "text/plain") {
        val file = File(filePath)
        if (!file.exists()) return

        val uri = FileProvider.getUriForFile(
            this, "${packageName}.fileprovider", file
        )
        val intent = Intent(Intent.ACTION_VIEW).apply {
            setDataAndType(uri, mimeType)
            addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        }
        if (intent.resolveActivity(packageManager) != null) {
            startActivity(Intent.createChooser(intent, "打开文件"))
        }
    }

    // ===== 文件导入：启动选择器 =====
    fun importFile(mimeType: String = "text/*") {
        //pendingPaths.clear()//可选：清空队列
        importState = 1
        importFileLauncher.launch(arrayOf(mimeType))
    }

    // ===== 文件导入：查询状态 =====
    /**
     * 获取导入状态。
     * 若状态为 2 或 3，则重置为 0 并返回重置前的值；其他状态原样返回。
     */
    @Synchronized
    fun getImportState(): Int {
        val current = importState
        if (current == 2 || current == 3) {
            importState = 0
        }
        return current
    }

    /**
     * 取出一个待导入的文件路径。不修改 importState。
     * 队列为空时返回空字符串。
     */
    @Synchronized
    fun getLastImportedPath(): String {
        return if (pendingPaths.isNotEmpty()) {
            pendingPaths.removeAt(0)
        } else {
            ""
        }
    }

    // ===== 文件导入：复制 Uri 内容到私有目录 =====
    private fun copyUriToPrivateStorage(uri: Uri): File? {
        return try {
            val inputStream: InputStream = contentResolver.openInputStream(uri) ?: return null
            val fileName = getFileNameFromUri(uri) ?: "imported_file"
            val destFile = File(filesDir, fileName)
            FileOutputStream(destFile).use { outputStream ->
                inputStream.copyTo(outputStream)
            }
            inputStream.close()
            destFile
        } catch (e: Exception) {
            e.printStackTrace()
            null
        }
    }

    // ===== 文件导入：从 Uri 获取文件名 =====
    private fun getFileNameFromUri(uri: Uri): String? {
        var name: String? = null
        contentResolver.query(uri, null, null, null, null)?.use { cursor ->
            val nameIndex = cursor.getColumnIndex(android.provider.OpenableColumns.DISPLAY_NAME)
            if (nameIndex >= 0 && cursor.moveToFirst()) {
                name = cursor.getString(nameIndex)
            }
        }
        return name
    }

    fun keepScreenOn(enable: Boolean) {
        runOnUiThread {
            if (enable) {
                window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
            } else {
                window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
            }
        }
    }

    // ===== B10 动态分辨率：Android 热状态/省电模式（0=正常 … 3=临界） =====
    fun getThermalFloor(): Int {
        val power = getSystemService(Context.POWER_SERVICE) as android.os.PowerManager
        val status = if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.Q)
            power.currentThermalStatus else android.os.PowerManager.THERMAL_STATUS_NONE
        if (status >= android.os.PowerManager.THERMAL_STATUS_CRITICAL) return 3
        if (status >= android.os.PowerManager.THERMAL_STATUS_SEVERE) return 2
        if (status >= android.os.PowerManager.THERMAL_STATUS_MODERATE) return 1
        return if (power.isPowerSaveMode) 1 else 0
    }

    // ===== 定位（LocationManager，不依赖 Google Play 服务） =====
    @Volatile private var lastLocation: android.location.Location? = null
    private var locationListening = false

    private val locationPermissionLauncher =
        registerForActivityResult(ActivityResultContracts.RequestPermission()) { granted: Boolean ->
            if (granted) startLocationUpdates()
        }

    private val locationListener = object : android.location.LocationListener {
        override fun onLocationChanged(loc: android.location.Location) {
            synchronized(this@MainActivity) {
                val cur = lastLocation
                if (cur == null || loc.accuracy <= cur.accuracy || loc.time - cur.time > 3000)
                    lastLocation = loc
            }
        }
        override fun onProviderEnabled(provider: String) {}
        override fun onProviderDisabled(provider: String) {}
        @Deprecated("Deprecated in Java")
        override fun onStatusChanged(provider: String?, status: Int, extras: android.os.Bundle?) {}
    }

    @Synchronized
    fun startLocationUpdates(): Boolean {
        if (androidx.core.content.ContextCompat.checkSelfPermission(
                this, android.Manifest.permission.ACCESS_FINE_LOCATION)
            != android.content.pm.PackageManager.PERMISSION_GRANTED) {
            locationPermissionLauncher.launch(android.Manifest.permission.ACCESS_FINE_LOCATION)
            return false
        }
        val lm = getSystemService(Context.LOCATION_SERVICE) as android.location.LocationManager
        if (locationListening) return true
        locationListening = true
        for (provider in listOf(
            android.location.LocationManager.GPS_PROVIDER,
            android.location.LocationManager.NETWORK_PROVIDER)) {
            try {
                lm.getLastKnownLocation(provider)?.let { lastLocation = it }
                lm.requestLocationUpdates(provider, 1000L, 0f, locationListener, android.os.Looper.getMainLooper())
            } catch (_: Exception) {}
        }
        return true
    }

    @Synchronized fun hasLocation(): Boolean = lastLocation != null
    @Synchronized fun getLatitude(): Double = lastLocation?.latitude ?: 0.0
    @Synchronized fun getLongitude(): Double = lastLocation?.longitude ?: 0.0
    @Synchronized fun getAccuracy(): Float = lastLocation?.accuracy ?: 1e9f
}