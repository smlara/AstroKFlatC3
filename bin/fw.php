<?php
// Catalogo del panel de flats AstroK: lista en JSON los firmwares y los
// instaladores de este directorio. Lo lee la app (ascom-driver/Firmware.cs).
// Los nombres los ponen scripts/build_fw.ps1 y ascom-driver/build.ps1:
//   astrokpanel_<variante>_v<x.y.z>_<yyyymmdd>.bin
//   AstroKPanel-Setup-<x.y.z>.exe
//   indi-astrok-panel_<x.y.z>_<arquitectura>.deb
// Lo que no sigue ese patron se ignora.

header('Content-Type: application/json; charset=utf-8');
header('Cache-Control: no-cache');

$dir = __DIR__;
$ruta = str_replace('\\', '/', dirname($_SERVER['SCRIPT_NAME'] ?? '/'));
$base = (isset($_SERVER['HTTPS']) && $_SERVER['HTTPS'] !== 'off' ? 'https' : 'http')
    . '://' . ($_SERVER['HTTP_HOST'] ?? 'localhost')
    . ($ruta === '.' ? '' : rtrim($ruta, '/')) . '/';

// Descripcion por variante; una nueva sin entrada aqui sale con la generica.
$descripciones = [
    'EL' => [
        'en' => 'For an electroluminescent panel with its USB inverter, dimmed through an XY-MOS module (PWM at 1 kHz). With or without the servo cover, set by the jumper.',
        'es' => 'Para panel electroluminiscente con su inversor USB, atenuado con modulo XY-MOS (PWM a 1 kHz). Con o sin tapa con servo, segun el jumper.',
    ],
];

function ficha($ruta, $base) {
    $nombre = basename($ruta);
    return [
        'file'     => $nombre,
        'url'      => $base . rawurlencode($nombre),
        'size'     => filesize($ruta),
        'sha256'   => hash_file('sha256', $ruta),
        'modified' => gmdate('c', filemtime($ruta)),
    ];
}

$firmwares = [];
foreach (glob($dir . '/*.bin') as $ruta) {
    if (!preg_match('/^astrokpanel_([A-Za-z0-9]+)_v(\d+\.\d+\.\d+)_(\d{4})(\d{2})(\d{2})\.bin$/', basename($ruta), $m)) {
        continue;
    }
    $firmwares[] = ficha($ruta, $base) + [
        'variant'     => $m[1],
        'version'     => $m[2],
        'date'        => "$m[3]-$m[4]-$m[5]",
        'description' => $descripciones[$m[1]] ?? [
            'en' => "AstroK flat panel firmware, $m[1] variant.",
            'es' => "Firmware del panel de flats AstroK, variante $m[1].",
        ],
    ];
}
usort($firmwares, function ($a, $b) {
    return version_compare($b['version'], $a['version'])
        ?: strcmp($b['date'], $a['date'])
        ?: strcmp($a['variant'], $b['variant']);
});

$apps = [];
foreach (glob($dir . '/*.exe') as $ruta) {
    if (!preg_match('/^AstroKPanel-Setup-(\d+\.\d+\.\d+)\.exe$/', basename($ruta), $m)) {
        continue;
    }
    $apps[] = ficha($ruta, $base) + ['product' => 'panel', 'version' => $m[1]];
}
usort($apps, function ($a, $b) {
    return version_compare($b['version'], $a['version']);
});

// Paquete del driver INDI para Linux (lo genera scripts/build_indi.ps1):
// indi-astrok-panel_<x.y.z>_<arquitectura>.deb.
$indi = [];
foreach (glob($dir . '/*.deb') as $ruta) {
    if (!preg_match('/^indi-astrok-panel_(\d+\.\d+\.\d+)_([a-z0-9]+)\.deb$/', basename($ruta), $m)) {
        continue;
    }
    $indi[] = ficha($ruta, $base) + ['version' => $m[1], 'arch' => $m[2]];
}
usort($indi, function ($a, $b) {
    return version_compare($b['version'], $a['version']) ?: strcmp($a['arch'], $b['arch']);
});

echo json_encode(['firmwares' => $firmwares, 'apps' => $apps, 'indi' => $indi], JSON_PRETTY_PRINT | JSON_UNESCAPED_SLASHES);
