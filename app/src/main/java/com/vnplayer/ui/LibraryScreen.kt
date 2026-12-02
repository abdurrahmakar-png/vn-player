package com.vnplayer.ui

import android.content.ClipData
import android.content.ClipboardManager
import android.content.Intent
import android.widget.Toast
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.combinedClickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Add
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.AssistChip
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.ExtendedFloatingActionButton
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.RadioButton
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.TopAppBar
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.vnplayer.engine.EngineLauncher
import com.vnplayer.library.Engine
import com.vnplayer.library.EngineDetector
import com.vnplayer.library.EngineLog
import com.vnplayer.library.Game
import com.vnplayer.library.GameRepository
import com.vnplayer.library.StoragePaths
import com.vnplayer.library.TextEncoding

@OptIn(ExperimentalMaterial3Api::class, ExperimentalFoundationApi::class)
@Composable
fun LibraryScreen(
    repo: GameRepository,
    hasStorageAccess: Boolean,
    requestStorageAccess: () -> Unit,
    report: EngineLog.Report? = null,
    onReportShown: () -> Unit = {},
) {
    val context = LocalContext.current
    var games by remember { mutableStateOf(repo.all()) }
    var message by remember { mutableStateOf<String?>(null) }
    var selected by remember { mutableStateOf<Game?>(null) }
    var logToShow by remember { mutableStateOf<Pair<String, String>?>(null) } // title to log text

    val pickFolder = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocumentTree()) { uri ->
        if (uri == null) return@rememberLauncherForActivityResult
        val folder = StoragePaths.treeUriToFile(context, uri)
        if (folder == null) {
            message = "Could not open that folder. Please pick a folder on the phone's storage or SD card."
            return@rememberLauncherForActivityResult
        }
        when (val r = EngineDetector.detect(folder)) {
            is EngineDetector.Result.Found -> {
                val game = repo.add(r.gameDir, r.engine)
                games = repo.all()
                message = "Added \"${game.title}\" (${game.engine.label})."
            }
            is EngineDetector.Result.NotFound -> message = r.reason
        }
    }

    Scaffold(
        topBar = { TopAppBar(title = { Text("VN Player") }) },
        floatingActionButton = {
            if (hasStorageAccess) {
                ExtendedFloatingActionButton(
                    onClick = { pickFolder.launch(null) },
                    icon = { Icon(Icons.Default.Add, null) },
                    text = { Text("Add game") },
                )
            }
        },
    ) { padding ->
        Box(Modifier.fillMaxSize().padding(padding)) {
            when {
                !hasStorageAccess -> CenterMessage(
                    "VN Player needs \"All files access\" so the engines can read your game folders.",
                    button = "Grant access", onClick = requestStorageAccess,
                )
                games.isEmpty() -> CenterMessage(
                    "No games yet.\n\nCopy a Higurashi (Steam), Ren'Py, KiriKiri, HUNEX or NScripter game folder to your phone, " +
                        "then tap \"Add game\" and select that folder.",
                )
                else -> LazyColumn(
                    contentPadding = PaddingValues(16.dp, 8.dp, 16.dp, 96.dp),
                    verticalArrangement = Arrangement.spacedBy(10.dp),
                ) {
                    items(games, key = { it.id }) { game ->
                        Card(
                            Modifier.fillMaxWidth().combinedClickable(
                                onClick = {
                                    repo.update(game.copy(lastPlayed = System.currentTimeMillis()))
                                    games = repo.all()
                                    EngineLauncher.launch(context, game)
                                },
                                onLongClick = { selected = game },
                            )
                        ) {
                            Row(Modifier.padding(16.dp), verticalAlignment = Alignment.CenterVertically) {
                                Column(Modifier.weight(1f)) {
                                    Text(game.title, style = MaterialTheme.typography.titleMedium,
                                        maxLines = 1, overflow = TextOverflow.Ellipsis)
                                    Text(game.path, style = MaterialTheme.typography.bodySmall,
                                        maxLines = 1, overflow = TextOverflow.Ellipsis,
                                        color = MaterialTheme.colorScheme.onSurfaceVariant)
                                }
                                Spacer(Modifier.width(8.dp))
                                AssistChip(onClick = { selected = game }, label = { Text(game.engine.label) })
                            }
                        }
                    }
                }
            }
        }
    }

    message?.let {
        AlertDialog(
            onDismissRequest = { message = null },
            confirmButton = { TextButton({ message = null }) { Text("OK") } },
            text = { Text(it) },
        )
    }

    selected?.let { game ->
        GameOptionsDialog(
            game = game,
            onDismiss = { selected = null },
            onChange = { repo.update(it); games = repo.all(); selected = null },
            onRemove = { repo.remove(game); games = repo.all(); selected = null },
            onShowLog = {
                selected = null
                logToShow = game.title to (EngineLog.lastLog(context, game.id)
                    ?: "No log yet. Start the game once, then come back here.")
            },
        )
    }

    report?.let {
        LogDialog("\"${it.title}\" closed with an error", it.text, onDismiss = onReportShown,
            intro = "Copy or share this log and send it to the developer to find out what went wrong.")
    }
    logToShow?.let { (title, text) -> LogDialog("Last log: $title", text, onDismiss = { logToShow = null }) }
}

@Composable
private fun LogDialog(title: String, log: String, onDismiss: () -> Unit, intro: String? = null) {
    val context = LocalContext.current
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(title) },
        text = {
            Column {
                intro?.let { Text(it, style = MaterialTheme.typography.bodySmall); Spacer(Modifier.height(8.dp)) }
                // Show the end of the log first: the error is almost always in the last lines.
                val scroll = rememberScrollState()
                LaunchedEffect(log) { scroll.scrollTo(scroll.maxValue) }
                Text(
                    log.takeLast(60_000),
                    Modifier.heightIn(max = 360.dp).verticalScroll(scroll).horizontalScroll(rememberScrollState()),
                    fontFamily = FontFamily.Monospace, fontSize = 10.sp, lineHeight = 12.sp,
                )
            }
        },
        confirmButton = {
            Row {
                TextButton({
                    val cm = context.getSystemService(ClipboardManager::class.java)
                    cm.setPrimaryClip(ClipData.newPlainText("VN Player log", log))
                    Toast.makeText(context, "Log copied", Toast.LENGTH_SHORT).show()
                }) { Text("Copy log") }
                TextButton({
                    val send = Intent(Intent.ACTION_SEND).setType("text/plain")
                        .putExtra(Intent.EXTRA_SUBJECT, "VN Player log")
                        .putExtra(Intent.EXTRA_TEXT, log.takeLast(90_000))
                    context.startActivity(Intent.createChooser(send, "Share log"))
                }) { Text("Share") }
            }
        },
        dismissButton = { TextButton(onDismiss) { Text("Close") } },
    )
}

@Composable
private fun GameOptionsDialog(
    game: Game, onDismiss: () -> Unit, onChange: (Game) -> Unit, onRemove: () -> Unit, onShowLog: () -> Unit,
) {
    var encoding by remember { mutableStateOf(game.encoding) }
    var title by remember { mutableStateOf(game.title) }
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(game.title) },
        text = {
            Column {
                OutlinedTextField(
                    value = title, onValueChange = { title = it },
                    label = { Text("Title") }, singleLine = true, modifier = Modifier.fillMaxWidth(),
                )
                Spacer(Modifier.height(8.dp))
                Text("Engine: ${game.engine.label}")
                TextButton(onShowLog) { Text("Show last log") }
                if (game.engine == Engine.NSCRIPTER) {
                    Spacer(Modifier.padding(4.dp))
                    Text("Script text encoding (change this if text looks garbled):",
                        style = MaterialTheme.typography.bodySmall)
                    listOf(
                        TextEncoding.AUTO to "Automatic",
                        TextEncoding.SJIS to "Japanese / English (Shift-JIS)",
                        TextEncoding.GBK to "Chinese (GBK)",
                    ).forEach { (value, label) ->
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            RadioButton(selected = encoding == value, onClick = { encoding = value })
                            Text(label)
                        }
                    }
                }
            }
        },
        confirmButton = { TextButton({ onChange(game.copy(encoding = encoding, title = title.trim().ifEmpty { game.title })) }) { Text("Save") } },
        dismissButton = { TextButton(onRemove) { Text("Remove from library") } },
    )
}

@Composable
private fun CenterMessage(text: String, button: String? = null, onClick: () -> Unit = {}) {
    Column(
        Modifier.fillMaxSize().padding(32.dp),
        verticalArrangement = Arrangement.Center,
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Text(text, style = MaterialTheme.typography.bodyLarge)
        if (button != null) {
            Spacer(Modifier.padding(8.dp))
            Button(onClick) { Text(button) }
        }
    }
}
