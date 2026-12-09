/* CrystalDiskInfo for DSM — desktop application.
 * Runs inside the DSM desktop: uses DSM's own Vue and window components
 * (v-app-instance, v-app-window), no iframe and no separate web server.
 */
(function () {
  'use strict';

  var APP = 'SYNO.SDS.App.CrystalDiskInfo';
  var BASE = (window.CDI_DEV_BASE || '/webman/3rdparty/crystaldiskinfo/');

  // ---------------------------------------------------------------- i18n
  var T = {
    enu: {
      overview: 'Overview', health: 'Drive Health', temperature: 'Temperature History', selftests: 'Self-Tests', settings: 'Alerts & Settings',
      lastScan: 'Last scan', refresh: 'Refresh', quickTestAll: 'Quick Self-Test (all)', never: 'never',
      good: 'Good', caution: 'Caution', bad: 'Bad', unknown: 'Unknown', asleep: 'Hibernating',
      attention: 'Attention required', allGood: 'All drives are healthy', noDrives: 'No drive found',
      attentionText: '{0} of {1} drives need attention', viewDetails: 'View drive details',
      healthCard: 'Health', tempLabel: 'Temperature', tempCard: 'Temperature (avg / max)', bays: 'Drive bays', driveList: 'Drive list', drives: '{0} drives',
      location: 'Location', model: 'Model', iface: 'Interface', capacity: 'Capacity', temp: 'Temp.', lastTest: 'Last self-test',
      written: 'written', hours: 'h', none: '—', daysAgo: '{0} d ago', today: 'today',
      short: 'Short', extended: 'Extended', conveyance: 'Conveyance', selective: 'Selective', offline: 'Offline', vendor: 'Vendor',
      passed: 'passed', failed: 'failed', aborted: 'aborted', interrupted: 'interrupted', running: 'running', fatal: 'failed',
      hex: 'Hex', dec: 'Dec', exportReport: 'Export report', runTest: 'Run self-test', shortTest: 'Short test (about {0} min)',
      extendedTest: 'Extended test (about {0})', abortTest: 'Stop running test',
      healthStatus: 'Health status', firmware: 'Firmware', serial: 'Serial number', transfer: 'Transfer mode', standard: 'Standard',
      features: 'Features', rotation: 'Rotation rate', buffer: 'Buffer size', powerCount: 'Power-on count', powerHours: 'Power-on hours',
      count: 'count', hoursLong: 'hours', lastShort: 'Last short test', lastExtended: 'Last extended test',
      hostReads: 'Total host reads', hostWrites: 'Total host writes', life: 'Remaining life', pool: 'Storage',
      attributes: 'S.M.A.R.T. attributes', updated: 'Updated {0} · every {1} min', id: 'ID', attrName: 'Attribute name',
      current: 'Current', worst: 'Worst', threshold: 'Threshold', raw: 'Raw values', vendorSpecific: 'Vendor specific',
      min: 'Min', max: 'Max', alertAt: 'Alert ≥ {0} °C', h24: '24 h', noHistory: 'Not enough data yet',
      reasonAttr: '{0} raw value {1} ≥ Caution threshold {2}', reasonBad: '{0} current value {1} is below threshold {2}',
      reasonLife: 'Remaining life {0} %', reasonNvme: 'NVMe critical warning or spare below threshold',
      reasonUnknown: 'S.M.A.R.T. data cannot be read', reasonAsleep: 'Drive is hibernating — showing the last known values',
      rulesShort: 'Caution: the raw value of 05, C5 or C6 reaches its threshold. Bad: any attribute\'s Current falls below the vendor Threshold.',
      range: 'Range', d1: '24 hours', d7: '7 days', d30: '30 days', d365: '1 year', tempOf: 'Temperature of each drive',
      testState: 'State', testRunning: 'Running — {0} %', idle: 'Idle', notSupported: 'Not supported', testLog: 'Self-test log',
      drive: 'Drive', type: 'Type', result: 'Result', atHours: 'At power-on hours', events: 'Recent events', date: 'Date', event: 'Event',
      tabAlerts: 'Alerts', tabSchedule: 'Self-Test Schedule', tabMonitoring: 'Monitoring', tabAbout: 'About',
      alertsInfo: 'Alerts are sent as DSM notifications to the administrators group.',
      notifyCaution: 'Notify me when a drive changes to Caution', notifyBad: 'Notify me when a drive changes to Bad',
      notifyDegradation: 'Notify me on degradation of 05 Reallocated Sectors, C4 Reallocation Events, C5 Current Pending Sectors or SSD life',
      notifyTemperature: 'Notify me when a drive reaches its temperature alert', weekly: 'Send a weekly health summary of all drives',
      thresholds: 'Thresholds', hddTemp: 'HDD temperature alert', ssdTemp: 'SSD / NVMe temperature alert',
      healthSetting: 'Health Status Setting',
      healthSettingHelp: 'Raw value at which an attribute raises Caution. 0 ignores the attribute. CrystalDiskInfo defaults: 1, 1, 1 and 10 % for life.',
      a05: '[05] Reallocated Sectors Count', aC5: '[C5] Current Pending Sector Count', aC6: '[C6] Uncorrectable Sector Count', aFF: '[FF] Remaining life (%)',
      defaults: 'Default', howEvaluated: 'How health is evaluated (CrystalDiskInfo rules)',
      ruleGood: 'No rule below is triggered.',
      ruleCaution: 'HDD: raw value of 05, C5 or C6 reaches its Health Status Setting threshold. SSD: remaining life at or below its threshold.',
      ruleBad: 'An attribute\'s Current value falls below the vendor Threshold. SSD: remaining life exhausted. NVMe: critical warning.',
      ruleUnknown: 'S.M.A.R.T. data cannot be read.',
      readEvery: 'Read S.M.A.R.T. every', keepHistory: 'Keep history for', minutes: '{0} minutes', hour1: '1 hour', hoursN: '{0} hours', daysN: '{0} days', yearsN: '{0} years',
      noWake: 'Don\'t wake drives in hibernation to read S.M.A.R.T.', postpone: 'Postpone scheduled self-tests during RAID scrubbing or rebuild',
      hideSerial: 'Mask serial numbers in the interface',
      schedShort: 'Short self-test', schedExtended: 'Extended self-test', enabled: 'Enabled', frequency: 'Frequency',
      daily: 'Every day', weeklyF: 'Every week', monthly: 'Every month', weekday: 'Day of week', dayOfMonth: 'Day of month', atHour: 'Start time',
      schedHelp: 'Scheduled tests run on every internal drive that supports self-tests. An extended test reads the whole surface and can take many hours on large drives; the array stays available but slower.',
      reset: 'Reset', apply: 'Apply', saved: 'Settings saved', saveFailed: 'Could not save settings',
      aboutText: 'An unofficial port of CrystalDiskInfo to Synology DSM. Health evaluation, vendor detection and attribute decoding are the original CrystalDiskInfo code (MIT licence, © hiyohiyo); device access and this interface were written for DSM.',
      diag: 'Download diagnostic file', diagHint: 'Debug log and drive data, with serial numbers masked. Attach it to a bug report.',
      developer: 'Developer', project: 'Project', basedOn: 'Original CrystalDiskInfo:', version: 'Package version', engine: 'Engine', service: 'Monitoring service', serviceOn: 'running', serviceOff: 'not running',
      stoppedTitle: 'The monitoring service is not running',
      stoppedText: 'Monitoring runs as a system service that DSM starts and stops with this package. It usually starts within a minute of the package. If it does not, open Package Center, stop CrystalDiskInfo for DSM and run it again.',
      stoppedHelp: 'If it still does not start, download the diagnostic file below and attach it to a bug report.',
      legacyText: 'A Task Scheduler boot-up task still runs "cdi service". It is no longer needed: delete it in Control Panel › Task Scheduler.',
      legacyDone: 'Done',
      confirmExtended: 'Start an extended self-test on {0}? It takes about {1} and slows the drive down while it runs.',
      confirmAll: 'Start a short self-test on all drives?', testStarted: 'Self-test started', testFailed: 'Could not start the self-test: {0}',
      refreshFailed: 'Refresh failed: {0}', loading: 'Loading…', sessionExpired: 'Your DSM session has expired or you are not an administrator.',
      ev601: 'Health status changed: {0} → {1}', ev701: 'Health status improved: {0} → {1}', ev602: 'Reallocated Sectors Count: {1} → {2}',
      ev603: 'Reallocation Event Count: {1} → {2}', ev604: 'Current Pending Sector Count: {1} → {2}', ev605: 'Uncorrectable Sector Count: {1} → {2}',
      ev702: 'Reallocated Sectors Count: {1} → {2}', ev703: 'Reallocation Event Count: {1} → {2}', ev704: 'Current Pending Sector Count: {1} → {2}',
      ev705: 'Uncorrectable Sector Count: {1} → {2}', ev606: 'Temperature {0} °C reached the alert level ({1} °C)',
      ev607: 'Remaining life: {0} % → {1} %', ev707: 'Remaining life: {0} % → {1} %', ev800: 'Self-test finished ({0}): {1}',
      ev801: 'Self-test started ({0}, {1})', ev802: 'Self-test stopped', manual: 'manual', scheduled: 'scheduled', demo: 'Demo data',
      weekdays: ['Sunday', 'Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday']
    },
    fre: {
      overview: 'Vue d\'ensemble', health: 'Santé des disques', temperature: 'Historique des températures', selftests: 'Autotests', settings: 'Alertes et paramètres',
      lastScan: 'Dernière analyse', refresh: 'Actualiser', quickTestAll: 'Autotest rapide (tous)', never: 'jamais',
      good: 'Correct', caution: 'Prudence', bad: 'Mauvais', unknown: 'Inconnu', asleep: 'En veille',
      attention: 'Attention requise', allGood: 'Tous les disques sont sains', noDrives: 'Aucun disque détecté',
      attentionText: '{0} disque(s) sur {1} demandent votre attention', viewDetails: 'Voir le détail du disque',
      healthCard: 'Santé', tempLabel: 'Température', tempCard: 'Température (moy. / max.)', bays: 'Baies', driveList: 'Liste des disques', drives: '{0} disques',
      location: 'Emplacement', model: 'Modèle', iface: 'Interface', capacity: 'Capacité', temp: 'Temp.', lastTest: 'Dernier autotest',
      written: 'écrits', hours: 'h', none: '—', daysAgo: 'il y a {0} j', today: 'aujourd\'hui',
      short: 'Rapide', extended: 'Étendu', conveyance: 'Transport', selective: 'Sélectif', offline: 'Hors ligne', vendor: 'Constructeur',
      passed: 'réussi', failed: 'échoué', aborted: 'annulé', interrupted: 'interrompu', running: 'en cours', fatal: 'échoué',
      hex: 'Hex', dec: 'Déc', exportReport: 'Exporter le rapport', runTest: 'Lancer un autotest', shortTest: 'Test rapide (environ {0} min)',
      extendedTest: 'Test étendu (environ {0})', abortTest: 'Arrêter le test en cours',
      healthStatus: 'État de santé', firmware: 'Firmware', serial: 'Numéro de série', transfer: 'Mode de transfert', standard: 'Norme',
      features: 'Fonctions', rotation: 'Vitesse de rotation', buffer: 'Taille du tampon', powerCount: 'Mises sous tension', powerHours: 'Heures de fonctionnement',
      count: 'fois', hoursLong: 'heures', lastShort: 'Dernier test rapide', lastExtended: 'Dernier test étendu',
      hostReads: 'Lectures hôte totales', hostWrites: 'Écritures hôte totales', life: 'Durée de vie restante', pool: 'Stockage',
      attributes: 'Attributs S.M.A.R.T.', updated: 'Mis à jour à {0} · toutes les {1} min', id: 'ID', attrName: 'Nom de l\'attribut',
      current: 'Actuel', worst: 'Pire', threshold: 'Seuil', raw: 'Valeurs brutes', vendorSpecific: 'Spécifique au constructeur',
      min: 'Min', max: 'Max', alertAt: 'Alerte ≥ {0} °C', h24: '24 h', noHistory: 'Pas encore assez de données',
      reasonAttr: '{0} : valeur brute {1} ≥ seuil de prudence {2}', reasonBad: '{0} : valeur actuelle {1} sous le seuil {2}',
      reasonLife: 'Durée de vie restante {0} %', reasonNvme: 'Alerte critique NVMe ou réserve sous le seuil',
      reasonUnknown: 'Les données S.M.A.R.T. sont illisibles', reasonAsleep: 'Disque en veille — dernières valeurs connues',
      rulesShort: 'Prudence : la valeur brute de 05, C5 ou C6 atteint son seuil. Mauvais : la valeur actuelle d\'un attribut passe sous le seuil du constructeur.',
      range: 'Période', d1: '24 heures', d7: '7 jours', d30: '30 jours', d365: '1 an', tempOf: 'Température de chaque disque',
      testState: 'État', testRunning: 'En cours — {0} %', idle: 'Inactif', notSupported: 'Non pris en charge', testLog: 'Journal des autotests',
      drive: 'Disque', type: 'Type', result: 'Résultat', atHours: 'Heures de fonctionnement', events: 'Événements récents', date: 'Date', event: 'Événement',
      tabAlerts: 'Alertes', tabSchedule: 'Planification des autotests', tabMonitoring: 'Surveillance', tabAbout: 'À propos',
      alertsInfo: 'Les alertes sont envoyées comme notifications DSM au groupe administrators.',
      notifyCaution: 'M\'avertir quand un disque passe à Prudence', notifyBad: 'M\'avertir quand un disque passe à Mauvais',
      notifyDegradation: 'M\'avertir en cas de dégradation de 05 Secteurs réalloués, C4 Événements de réallocation, C5 Secteurs en attente ou de la durée de vie SSD',
      notifyTemperature: 'M\'avertir quand un disque atteint son seuil de température', weekly: 'Envoyer un résumé hebdomadaire de la santé des disques',
      thresholds: 'Seuils', hddTemp: 'Alerte de température HDD', ssdTemp: 'Alerte de température SSD / NVMe',
      healthSetting: 'Réglage de l\'état de santé',
      healthSettingHelp: 'Valeur brute à partir de laquelle un attribut déclenche Prudence. 0 ignore l\'attribut. Valeurs par défaut de CrystalDiskInfo : 1, 1, 1 et 10 % pour la durée de vie.',
      a05: '[05] Secteurs réalloués', aC5: '[C5] Secteurs en attente de réallocation', aC6: '[C6] Secteurs non corrigeables', aFF: '[FF] Durée de vie restante (%)',
      defaults: 'Par défaut', howEvaluated: 'Évaluation de la santé (règles CrystalDiskInfo)',
      ruleGood: 'Aucune des règles ci-dessous n\'est déclenchée.',
      ruleCaution: 'HDD : la valeur brute de 05, C5 ou C6 atteint son seuil. SSD : durée de vie restante inférieure ou égale à son seuil.',
      ruleBad: 'La valeur actuelle d\'un attribut passe sous le seuil du constructeur. SSD : durée de vie épuisée. NVMe : alerte critique.',
      ruleUnknown: 'Les données S.M.A.R.T. sont illisibles.',
      readEvery: 'Lire S.M.A.R.T. toutes les', keepHistory: 'Conserver l\'historique', minutes: '{0} minutes', hour1: '1 heure', hoursN: '{0} heures', daysN: '{0} jours', yearsN: '{0} ans',
      noWake: 'Ne pas réveiller les disques en veille pour lire S.M.A.R.T.', postpone: 'Reporter les autotests planifiés pendant un nettoyage ou une reconstruction RAID',
      hideSerial: 'Masquer les numéros de série dans l\'interface',
      schedShort: 'Autotest rapide', schedExtended: 'Autotest étendu', enabled: 'Activé', frequency: 'Fréquence',
      daily: 'Tous les jours', weeklyF: 'Toutes les semaines', monthly: 'Tous les mois', weekday: 'Jour de la semaine', dayOfMonth: 'Jour du mois', atHour: 'Heure de début',
      schedHelp: 'Les tests planifiés s\'exécutent sur chaque disque interne compatible. Un test étendu lit toute la surface et peut durer de nombreuses heures sur un grand disque ; la grappe reste disponible mais plus lente.',
      reset: 'Réinitialiser', apply: 'Appliquer', saved: 'Paramètres enregistrés', saveFailed: 'Impossible d\'enregistrer les paramètres',
      aboutText: 'Portage non officiel de CrystalDiskInfo pour Synology DSM. L\'évaluation de la santé, la détection des constructeurs et le décodage des attributs sont le code d\'origine de CrystalDiskInfo (licence MIT, © hiyohiyo) ; l\'accès aux disques et cette interface ont été écrits pour DSM.',
      diag: 'Télécharger le fichier de diagnostic', diagHint: 'Journal de débogage et données des disques, numéros de série masqués. À joindre à un rapport de bogue.',
      developer: 'Développeur', project: 'Projet', basedOn: 'CrystalDiskInfo d\'origine :', version: 'Version du paquet', engine: 'Moteur', service: 'Service de surveillance', serviceOn: 'en fonctionnement', serviceOff: 'arrêté',
      stoppedTitle: 'Le service de surveillance est arrêté',
      stoppedText: 'La surveillance est un service système que DSM démarre et arrête avec ce paquet. Il démarre en général moins d\'une minute après le paquet. Sinon, ouvrez le Centre de paquets, arrêtez CrystalDiskInfo for DSM puis exécutez-le à nouveau.',
      stoppedHelp: 'S\'il ne démarre toujours pas, téléchargez le fichier de diagnostic ci-dessous et joignez-le à un rapport de bogue.',
      legacyText: 'Une tâche de démarrage du Planificateur de tâches exécute encore « cdi service ». Elle n\'est plus nécessaire : supprimez-la dans Panneau de configuration › Planificateur de tâches.',
      legacyDone: 'C\'est fait',
      confirmExtended: 'Lancer un autotest étendu sur {0} ? Il dure environ {1} et ralentit le disque pendant son exécution.',
      confirmAll: 'Lancer un autotest rapide sur tous les disques ?', testStarted: 'Autotest lancé', testFailed: 'Impossible de lancer l\'autotest : {0}',
      refreshFailed: 'Échec de l\'actualisation : {0}', loading: 'Chargement…', sessionExpired: 'Votre session DSM a expiré ou vous n\'êtes pas administrateur.',
      ev601: 'État de santé modifié : {0} → {1}', ev701: 'État de santé amélioré : {0} → {1}', ev602: 'Secteurs réalloués : {1} → {2}',
      ev603: 'Événements de réallocation : {1} → {2}', ev604: 'Secteurs en attente : {1} → {2}', ev605: 'Secteurs non corrigeables : {1} → {2}',
      ev702: 'Secteurs réalloués : {1} → {2}', ev703: 'Événements de réallocation : {1} → {2}', ev704: 'Secteurs en attente : {1} → {2}',
      ev705: 'Secteurs non corrigeables : {1} → {2}', ev606: 'Température de {0} °C : seuil d\'alerte atteint ({1} °C)',
      ev607: 'Durée de vie restante : {0} % → {1} %', ev707: 'Durée de vie restante : {0} % → {1} %', ev800: 'Autotest terminé ({0}) : {1}',
      ev801: 'Autotest lancé ({0}, {1})', ev802: 'Autotest arrêté', manual: 'manuel', scheduled: 'planifié', demo: 'Données de démonstration',
      weekdays: ['Dimanche', 'Lundi', 'Mardi', 'Mercredi', 'Jeudi', 'Vendredi', 'Samedi']
    }
  };

  function dsmLang() {
    var l = '';
    try { l = (window.SYNO && SYNO.SDS && SYNO.SDS.Session && SYNO.SDS.Session.lang) || (typeof window._S === 'function' && window._S('lang')) || ''; } catch (e) { l = ''; }
    if (!l || l === 'def') l = /^fr/i.test(navigator.language || '') ? 'fre' : 'enu';
    return T[l] ? l : 'enu';
  }

  function fmt(s) {
    var a = arguments;
    return String(s).replace(/\{(\d)\}/g, function (m, i) { return a[+i + 1] === undefined ? '' : a[+i + 1]; });
  }

  // ---------------------------------------------------------------- API
  // Errors of this application are kept for the diagnostic file and copied to the NAS log.
  var clientErrors = [];
  function noteError(msg) {
    msg = String(msg).slice(0, 1500);
    if (clientErrors.length >= 30) return;
    clientErrors.push(new Date().toISOString() + ' ' + msg);
    try { api('POST', 'm=clientlog', { message: msg }); } catch (e) { /* nothing more to do */ }
  }
  window.addEventListener('error', function (ev) {
    if (ev && ev.filename && String(ev.filename).indexOf('crystaldiskinfo') !== -1) noteError(ev.message + ' at ' + ev.filename + ':' + ev.lineno + ':' + ev.colno);
  });

  function api(method, query, body) {
    var headers = { 'X-Requested-With': 'XMLHttpRequest' };
    try { if (SYNO.SDS.Session.SynoToken) headers['X-SYNO-TOKEN'] = SYNO.SDS.Session.SynoToken; } catch (e) { /* dev harness */ }
    var opt = { method: method, credentials: 'same-origin', headers: headers, cache: 'no-store' };
    if (body !== undefined) { headers['Content-Type'] = 'application/json'; opt.body = JSON.stringify(body); }
    return fetch(BASE + 'api.cgi?' + query, opt).then(function (r) {
      return r.json().then(function (j) { j.httpStatus = r.status; return j; }, function () { return { ok: false, error: 'http_' + r.status, httpStatus: r.status }; });
    }, function (e) { return { ok: false, error: String(e) }; });
  }

  var ICONS = {
    overview: '<rect x="3" y="3" width="7" height="7" rx="1"/><rect x="14" y="3" width="7" height="7" rx="1"/><rect x="3" y="14" width="7" height="7" rx="1"/><rect x="14" y="14" width="7" height="7" rx="1"/>',
    health: '<rect x="3" y="5" width="18" height="14" rx="2"/><circle cx="16" cy="12" r="2"/>',
    temperature: '<path d="M14 14.8V5a2 2 0 0 0-4 0v9.8a4 4 0 1 0 4 0z"/>',
    selftests: '<rect x="4" y="3" width="16" height="18" rx="2"/><path d="M8.5 12.5l2.5 2.5 4.5-5"/>',
    settings: '<path d="M18 16v-5a6 6 0 0 0-12 0v5l-2 2h16z"/><path d="M10 21h4"/>'
  };

  var TEMPLATE = [
    '<v-app-instance class-name="' + APP + '.Instance">',
    '<v-app-window ref="win" :width="1180" :height="720" :min-width="900" :min-height="560" :resizable="true" syno-id="' + APP + '.Window">',
    '<div class="cdi-app" ref="root">',

    // sidebar
    '<div class="cdi-side">',
    '  <a v-for="v in views" :key="v" class="cdi-nav" :class="{on: view===v}" @click="go(v)">',
    '    <svg viewBox="0 0 24 24" v-html="icons[v]"></svg><span>{{ t[v] }}</span></a>',
    '  <div class="cdi-foot">{{ t.engine }}: CrystalDiskInfo {{ engine }}<br>{{ t.version }} {{ version }}<span v-if="demo"><br>{{ t.demo }}</span></div>',
    '</div>',

    '<div class="cdi-main">',
    '<div v-if="toast" class="cdi-toast" :class="toast.kind">{{ toast.text }}</div>',

    // not loaded / errors / setup
    '<div v-if="loaded && legacyTask" class="cdi-legacy" role="status"><span>{{ t.legacyText }}</span>',
    '  <button class="cdi-btn" @click="dismissLegacy">{{ t.legacyDone }}</button></div>',
    '<div v-if="!loaded" class="cdi-center">{{ authError ? t.sessionExpired : t.loading }}</div>',
    '<div v-else-if="!serviceRunning && view!==\'settings\'" class="cdi-pad">',
    '  <div class="cdi-card cdi-setup"><h2>{{ t.stoppedTitle }}</h2><p>{{ t.stoppedText }}</p><p>{{ t.stoppedHelp }}</p></div>',
    '  <p class="cdi-diag"><a class="cdi-link" @click="diagnostic">{{ t.diag }}</a></p>',
    '</div>',

    // ---------------- Overview
    '<div v-else-if="view===\'overview\'" class="cdi-pad">',
    '  <div class="cdi-head"><h1>{{ t.overview }}</h1><span class="cdi-muted">{{ t.lastScan }}: {{ scanText }}</span>',
    '    <button class="cdi-btn" :disabled="busy" @click="refresh">{{ t.refresh }}</button>',
    '    <button class="cdi-btn primary" :disabled="busy" @click="testAll">{{ t.quickTestAll }}</button></div>',
    '  <div class="cdi-row3">',
    '    <div class="cdi-card cdi-banner" :class="worst">',
    '      <div class="cdi-sign" :class="worst"><svg viewBox="0 0 24 24"><path v-if="worst===\'good\'" d="M5 12.5l4.5 4.5L19 7.5"/><g v-else><path d="M12 3.5L2.5 20h19z"/><path d="M12 10v4.5M12 17.2v.3"/></g></svg></div>',
    '      <div><div class="cdi-banner-title">{{ bannerTitle }}</div>',
    '      <div v-if="attention.length">{{ fmtT(\'attentionText\', attention.length, drives.length) }}<span v-for="d in attention" :key="d.dev"><br>{{ d.location }}: {{ reason(d) }}</span><br>',
    '      <a class="cdi-link" @click="open(attention[0])">{{ t.viewDetails }}</a></div></div>',
    '    </div>',
    '    <div class="cdi-card"><div class="cdi-label">{{ t.healthCard }}</div><div class="cdi-counts">',
    '      <span><b class="good">{{ counts.good }}</b> {{ t.good }}</span><span><b class="caution">{{ counts.caution }}</b> {{ t.caution }}</span>',
    '      <span><b class="bad">{{ counts.bad }}</b> {{ t.bad }}</span><span><b class="unknown">{{ counts.unknown }}</b> {{ t.unknown }}</span></div></div>',
    '    <div class="cdi-card"><div class="cdi-label">{{ t.tempCard }}</div><div v-if="temps.max!==null"><span class="cdi-big">{{ temps.avg }} °C</span> / {{ temps.max }} °C ({{ temps.where }})</div><div v-else class="cdi-big">—</div></div>',
    '  </div>',
    '  <div class="cdi-card"><h3>{{ t.bays }}</h3><div class="cdi-bays">',
    '    <div v-for="d in drives" :key="d.dev" class="cdi-bay" :class="d.status" @click="open(d)">',
    '      <div class="cdi-bay-top"><b>{{ d.location }}</b><span class="cdi-pill" :class="d.status">{{ pill(d) }}</span></div>',
    '      <div>{{ shortModel(d) }} · {{ d.sizeText }}<span v-if="d.role"> · {{ d.role }}</span></div>',
    '      <div class="cdi-muted">{{ d.asleep ? t.asleep : tempText(d) }} · {{ usage(d) }}</div></div>',
    '  </div></div>',
    '  <div class="cdi-card nopad"><div class="cdi-card-head"><h3>{{ t.driveList }}</h3><span class="cdi-muted">{{ fmtT(\'drives\', drives.length) }}</span></div>',
    '  <table class="cdi-table"><thead><tr><th>{{ t.location }}</th><th>{{ t.model }}</th><th>{{ t.iface }}</th><th>{{ t.capacity }}</th><th>{{ t.healthCard }}</th><th>{{ t.temp }}</th><th>{{ t.lastTest }}</th></tr></thead>',
    '  <tbody><tr v-for="d in drives" :key="d.dev" class="click" @click="open(d)"><td>{{ d.location }}</td><td>{{ d.model || d.dev }}</td><td>{{ ifaceText(d) }}</td><td>{{ d.sizeText }}</td>',
    '  <td><span class="cdi-pill" :class="d.status">{{ pill(d) }}</span></td><td>{{ d.asleep ? t.asleep : tempText(d) }}</td><td class="cdi-muted">{{ lastTest(d) }}</td></tr></tbody></table></div>',
    '</div>',

    // ---------------- Drive Health
    '<div v-else-if="view===\'health\'" class="cdi-pad">',
    '  <div class="cdi-card cdi-tabsbar"><a v-for="d in drives" :key="d.dev" class="cdi-dtab" :class="{on: sel && sel.dev===d.dev}" @click="open(d)">',
    '    <i class="cdi-dot" :class="d.status"></i><span><b>{{ d.location }}</b><br><small>{{ pill(d) }} · {{ d.asleep ? t.asleep : tempText(d) }}</small></span></a></div>',
    '  <div v-if="sel" class="cdi-stack">',
    '  <div class="cdi-head"><div class="grow"><h1>{{ sel.model || sel.dev }} · {{ sel.sizeExact || sel.sizeText }}</h1><div class="cdi-muted">{{ sel.location }}<span v-if="sel.pool"> · {{ sel.pool }}</span><span v-if="sel.role"> · {{ sel.role }}</span></div></div>',
    '    <span class="cdi-seg"><a :class="{on: rawHex}" @click="rawHex=true">{{ t.hex }}</a><a :class="{on: !rawHex}" @click="rawHex=false">{{ t.dec }}</a></span>',
    '    <button class="cdi-btn" @click="exportReport">{{ t.exportReport }}</button>',
    '    <span class="cdi-menu"><button class="cdi-btn primary" :disabled="busy || !canTest(sel)" @click="menu=!menu">{{ t.runTest }} <i class="cdi-caret"></i></button>',
    '      <div v-if="menu" class="cdi-pop"><a @click="test(sel,\'short\')">{{ fmtT(\'shortTest\', sel.selfTest.shortMinutes || 2) }}</a>',
    '      <a @click="test(sel,\'extended\')">{{ fmtT(\'extendedTest\', duration(sel.selfTest.extendedMinutes)) }}</a>',
    '      <a v-if="sel.selfTest.running" @click="test(sel,\'abort\')">{{ t.abortTest }}</a></div></span></div>',
    '  <div class="cdi-row3 health">',
    '    <div class="cdi-card"><div class="cdi-label">{{ t.healthStatus }}</div><div class="cdi-status" :class="sel.status"><div class="cdi-status-word">{{ pill(sel) }}</div><div>{{ reason(sel) }}</div></div><p class="cdi-small cdi-muted">{{ t.rulesShort }}</p></div>',
    '    <div class="cdi-card"><div class="cdi-card-head flat"><span class="cdi-label">{{ t.tempLabel }}</span><span class="cdi-muted">{{ t.h24 }}</span></div>',
    '      <div class="cdi-big">{{ tempText(sel) }}</div>',
    '      <svg v-if="spark.path" class="cdi-spark" viewBox="0 0 300 70" preserveAspectRatio="none"><line v-if="spark.alarmY!==null" x1="0" x2="300" :y1="spark.alarmY" :y2="spark.alarmY" class="alarm"/><path :d="spark.path"/></svg>',
    '      <div v-else class="cdi-spark cdi-muted cdi-small">{{ t.noHistory }}</div>',
    '      <div class="cdi-sparkfoot cdi-small cdi-muted"><span v-if="spark.path">{{ t.min }} {{ spark.min }} °C</span><span v-if="spark.path">{{ t.max }} {{ spark.max }} °C</span><span>{{ fmtT(\'alertAt\', sel.alarmTemperature) }}</span></div></div>',
    '    <div class="cdi-card"><div class="cdi-kv"><div v-for="r in info" :key="r[0]"><span class="cdi-muted">{{ r[0] }}</span><span>{{ r[1] }}</span></div></div></div>',
    '  </div>',
    '  <div class="cdi-card nopad"><div class="cdi-card-head"><h3>{{ t.attributes }}</h3><span class="cdi-muted">{{ fmtT(\'updated\', scanTime, interval) }}</span></div>',
    '  <table class="cdi-table attrs"><thead><tr><th class="dot"></th><th>{{ t.id }}</th><th>{{ t.attrName }}</th><th class="r">{{ t.current }}</th><th class="r">{{ t.worst }}</th><th class="r">{{ t.threshold }}</th><th class="r">{{ t.raw }}</th></tr></thead>',
    '  <tbody><tr v-for="a in sel.attributes" :key="a.id" :class="a.status"><td class="dot"><i class="cdi-dot" :class="a.status"></i></td><td class="mono">{{ a.id }}</td><td class="name">{{ attrName(sel, a.id) }}</td>',
    '  <td class="r">{{ dash(a.cur) }}</td><td class="r">{{ dash(a.wor) }}</td><td class="r">{{ dash(a.thr) }}</td><td class="r mono">{{ rawHex ? a.raw : a.rawNum }}</td></tr></tbody></table></div>',
    '  </div>',
    '</div>',

    // ---------------- Temperature History
    '<div v-else-if="view===\'temperature\'" class="cdi-pad">',
    '  <div class="cdi-head"><h1>{{ t.temperature }}</h1><span class="cdi-muted">{{ t.range }}</span>',
    '    <span class="cdi-seg"><a v-for="r in ranges" :key="r.d" :class="{on: days===r.d}" @click="setDays(r.d)">{{ t[r.k] }}</a></span></div>',
    '  <div class="cdi-card"><h3>{{ t.tempOf }}</h3>',
    '    <svg class="cdi-chart" viewBox="0 0 1000 320" preserveAspectRatio="none">',
    '      <g v-for="g in chart.grid" :key="g.v"><line x1="40" x2="1000" :y1="g.y" :y2="g.y" class="grid"/><text x="34" :y="g.y+4" text-anchor="end">{{ g.v }}</text></g>',
    '      <path v-for="s in chart.series" :key="s.dev" :d="s.path" :stroke="s.color" /></svg>',
    '    <div class="cdi-axis cdi-small cdi-muted"><span>{{ chart.from }}</span><span>{{ chart.to }}</span></div>',
    '    <div v-if="!chart.series.length" class="cdi-muted">{{ t.noHistory }}</div>',
    '  </div>',
    '  <div class="cdi-card nopad"><table class="cdi-table"><thead><tr><th></th><th>{{ t.drive }}</th><th>{{ t.model }}</th><th class="r">{{ t.current }}</th><th class="r">{{ t.min }}</th><th class="r">{{ t.max }}</th><th class="r">{{ t.threshold }}</th></tr></thead>',
    '    <tbody><tr v-for="s in chart.rows" :key="s.dev"><td class="dot"><i class="cdi-dot" :style="{background: s.color}"></i></td><td>{{ s.location }}</td><td>{{ s.model }}</td><td class="r">{{ s.cur }}</td><td class="r">{{ s.min }}</td><td class="r">{{ s.max }}</td><td class="r">{{ s.alarm }} °C</td></tr></tbody></table></div>',
    '</div>',

    // ---------------- Self-tests
    '<div v-else-if="view===\'selftests\'" class="cdi-pad">',
    '  <div class="cdi-head"><h1>{{ t.selftests }}</h1><button class="cdi-btn" :disabled="busy" @click="refresh">{{ t.refresh }}</button><button class="cdi-btn primary" :disabled="busy" @click="testAll">{{ t.quickTestAll }}</button></div>',
    '  <div class="cdi-card nopad"><table class="cdi-table"><thead><tr><th>{{ t.drive }}</th><th>{{ t.model }}</th><th>{{ t.testState }}</th><th>{{ t.lastShort }}</th><th>{{ t.lastExtended }}</th><th></th></tr></thead>',
    '    <tbody><tr v-for="d in drives" :key="d.dev"><td>{{ d.location }}</td><td>{{ d.model || d.dev }}</td>',
    '    <td><span v-if="!canTest(d)" class="cdi-muted">{{ d.asleep ? t.asleep : t.notSupported }}</span><span v-else-if="d.selfTest.running"><span class="cdi-bar"><i :style="{width: (d.selfTest.progress||0)+\'%\'}"></i></span> {{ fmtT(\'testRunning\', d.selfTest.progress||0) }}</span><span v-else>{{ t.idle }}</span></td>',
    '    <td>{{ lastOf(d,\'short\') }}</td><td>{{ lastOf(d,\'extended\') }}</td>',
    '    <td class="r nowrap"><button class="cdi-btn small" :disabled="busy || !canTest(d)" @click="test(d,\'short\')">{{ t.short }}</button> <button class="cdi-btn small" :disabled="busy || !canTest(d)" @click="test(d,\'extended\')">{{ t.extended }}</button>',
    '      <button v-if="d.selfTest && d.selfTest.running" class="cdi-btn small" :disabled="busy" @click="test(d,\'abort\')">■</button></td></tr></tbody></table></div>',
    '  <div class="cdi-card nopad"><div class="cdi-card-head"><h3>{{ t.testLog }}</h3></div><table class="cdi-table"><thead><tr><th>{{ t.drive }}</th><th>{{ t.type }}</th><th>{{ t.result }}</th><th class="r">{{ t.atHours }}</th><th></th></tr></thead>',
    '    <tbody><tr v-for="(r,i) in testLog" :key="i"><td>{{ r.location }}</td><td>{{ t[r.type] || r.type }}</td><td><span class="cdi-pill" :class="r.cls">{{ t[r.result] || r.result }}</span></td><td class="r">{{ r.poh }}</td><td class="cdi-muted">{{ r.ago }}</td></tr>',
    '    <tr v-if="!testLog.length"><td colspan="5" class="cdi-muted">{{ t.none }}</td></tr></tbody></table></div>',
    '  <div class="cdi-card nopad"><div class="cdi-card-head"><h3>{{ t.events }}</h3></div><table class="cdi-table"><thead><tr><th>{{ t.date }}</th><th>{{ t.drive }}</th><th>{{ t.event }}</th></tr></thead>',
    '    <tbody><tr v-for="(e,i) in eventRows" :key="i"><td class="nowrap">{{ e.when }}</td><td>{{ e.location }}</td><td><i class="cdi-dot" :class="e.level===\'warning\' ? \'caution\' : \'good\'"></i> {{ e.text }}</td></tr>',
    '    <tr v-if="!eventRows.length"><td colspan="3" class="cdi-muted">{{ t.none }}</td></tr></tbody></table></div>',
    '</div>',

    // ---------------- Alerts & Settings
    '<div v-else-if="view===\'settings\' && form" class="cdi-settings">',
    '  <div class="cdi-tabs"><a v-for="x in tabs" :key="x" :class="{on: tab===x}" @click="tab=x">{{ t[\'tab\'+x] }}</a></div>',
    '  <div class="cdi-pad grow scroll">',
    '  <div v-if="tab===\'Alerts\'"><div class="cdi-info">{{ t.alertsInfo }}</div><div class="cdi-cols"><div>',
    '    <h3>{{ t.healthStatus }}</h3>',
    '    <label class="cdi-check"><input type="checkbox" v-model="form.alerts.caution"> {{ t.notifyCaution }}</label>',
    '    <label class="cdi-check"><input type="checkbox" v-model="form.alerts.bad"> {{ t.notifyBad }}</label>',
    '    <label class="cdi-check"><input type="checkbox" v-model="form.alerts.degradation"> {{ t.notifyDegradation }}</label>',
    '    <label class="cdi-check"><input type="checkbox" v-model="form.alerts.temperature"> {{ t.notifyTemperature }}</label>',
    '    <label class="cdi-check"><input type="checkbox" v-model="form.alerts.weeklySummary"> {{ t.weekly }}</label>',
    '    <h3>{{ t.thresholds }}</h3>',
    '    <div class="cdi-field"><span>{{ t.hddTemp }}</span><input type="number" min="20" max="90" v-model.number="form.thresholds.hddTemp"> °C</div>',
    '    <div class="cdi-field"><span>{{ t.ssdTemp }}</span><input type="number" min="20" max="100" v-model.number="form.thresholds.ssdTemp"> °C</div>',
    '  </div><div>',
    '    <h3>{{ t.healthSetting }}</h3><p class="cdi-muted">{{ t.healthSettingHelp }}</p>',
    '    <div class="cdi-field"><span>{{ t.a05 }}</span><input type="number" min="0" max="65535" v-model.number="form.healthStatus.t05"></div>',
    '    <div class="cdi-field"><span>{{ t.aC5 }}</span><input type="number" min="0" max="65535" v-model.number="form.healthStatus.tC5"></div>',
    '    <div class="cdi-field"><span>{{ t.aC6 }}</span><input type="number" min="0" max="65535" v-model.number="form.healthStatus.tC6"></div>',
    '    <div class="cdi-field"><span>{{ t.aFF }}</span><input type="number" min="0" max="99" v-model.number="form.healthStatus.tFF"></div>',
    '    <button class="cdi-btn" @click="healthDefaults">{{ t.defaults }}</button>',
    '    <div class="cdi-rules"><b>{{ t.howEvaluated }}</b>',
    '      <div><span class="cdi-pill good">{{ t.good }}</span><span>{{ t.ruleGood }}</span></div><div><span class="cdi-pill caution">{{ t.caution }}</span><span>{{ t.ruleCaution }}</span></div>',
    '      <div><span class="cdi-pill bad">{{ t.bad }}</span><span>{{ t.ruleBad }}</span></div><div><span class="cdi-pill unknown">{{ t.unknown }}</span><span>{{ t.ruleUnknown }}</span></div></div>',
    '  </div></div></div>',
    '  <div v-if="tab===\'Schedule\'"><p class="cdi-muted">{{ t.schedHelp }}</p><div class="cdi-cols"><div v-for="k in [\'short\',\'extended\']" :key="k">',
    '    <h3>{{ k===\'short\' ? t.schedShort : t.schedExtended }}</h3>',
    '    <label class="cdi-check"><input type="checkbox" v-model="form.schedule[k].enabled"> {{ t.enabled }}</label>',
    '    <div class="cdi-field"><span>{{ t.frequency }}</span><select v-model="form.schedule[k].frequency" :disabled="!form.schedule[k].enabled"><option value="daily">{{ t.daily }}</option><option value="weekly">{{ t.weeklyF }}</option><option value="monthly">{{ t.monthly }}</option></select></div>',
    '    <div class="cdi-field" v-if="form.schedule[k].frequency===\'weekly\'"><span>{{ t.weekday }}</span><select v-model.number="form.schedule[k].weekday" :disabled="!form.schedule[k].enabled"><option v-for="(w,i) in t.weekdays" :key="i" :value="i">{{ w }}</option></select></div>',
    '    <div class="cdi-field" v-if="form.schedule[k].frequency===\'monthly\'"><span>{{ t.dayOfMonth }}</span><select v-model.number="form.schedule[k].day" :disabled="!form.schedule[k].enabled"><option v-for="n in 28" :key="n" :value="n">{{ n }}</option></select></div>',
    '    <div class="cdi-field"><span>{{ t.atHour }}</span><select v-model.number="form.schedule[k].hour" :disabled="!form.schedule[k].enabled"><option v-for="n in 24" :key="n" :value="n-1">{{ (n-1 < 10 ? \'0\' : \'\') + (n-1) }}:00</option></select></div>',
    '  </div></div></div>',
    '  <div v-if="tab===\'Monitoring\'">',
    '    <div class="cdi-field wide"><span>{{ t.readEvery }}</span><select v-model.number="form.monitoring.intervalMinutes"><option v-for="o in intervals" :key="o.v" :value="o.v">{{ o.l }}</option></select></div>',
    '    <div class="cdi-field wide"><span>{{ t.keepHistory }}</span><select v-model.number="form.monitoring.historyDays"><option v-for="o in keeps" :key="o.v" :value="o.v">{{ o.l }}</option></select></div>',
    '    <label class="cdi-check"><input type="checkbox" v-model="form.monitoring.noWake"> {{ t.noWake }}</label>',
    '    <label class="cdi-check"><input type="checkbox" v-model="form.monitoring.postponeDuringRaid"> {{ t.postpone }}</label>',
    '    <label class="cdi-check"><input type="checkbox" v-model="form.display.hideSerial"> {{ t.hideSerial }}</label>',
    '  </div>',
    '  <div v-if="tab===\'About\'"><h3>CrystalDiskInfo for DSM</h3><p>{{ t.aboutText }}</p>',
    '    <div class="cdi-kv one"><div><span class="cdi-muted">{{ t.developer }}</span><span><a class="cdi-link" href="https://github.com/shadowmedicis" target="_blank" rel="noopener">@shadowmedicis</a></span></div>',
    '    <div><span class="cdi-muted">{{ t.project }}</span><span><a class="cdi-link" href="https://github.com/shadowmedicis/CrystalDiskInfo_for_DSM" target="_blank" rel="noopener">github.com/shadowmedicis/CrystalDiskInfo_for_DSM</a></span></div>',
    '    <div><span class="cdi-muted">{{ t.version }}</span><span>{{ version }}</span></div><div><span class="cdi-muted">{{ t.engine }}</span><span>CrystalDiskInfo {{ engine }}</span></div>',
    '    <div><span class="cdi-muted">{{ t.service }}</span><span>{{ serviceRunning ? t.serviceOn : t.serviceOff }}</span></div></div>',
    '    <p>{{ t.basedOn }} <a class="cdi-link" href="https://crystalmark.info/en/software/crystaldiskinfo/" target="_blank" rel="noopener">crystalmark.info</a> · <a class="cdi-link" href="https://github.com/hiyohiyo/CrystalDiskInfo" target="_blank" rel="noopener">github.com/hiyohiyo/CrystalDiskInfo</a></p>',
    '    <p><button type="button" class="cdi-btn" @click="diagnostic">{{ t.diag }}</button> <span class="cdi-muted cdi-small">{{ t.diagHint }}</span></p></div>',
    '  </div>',
    '  <div class="cdi-actions" v-if="tab!==\'About\'"><button class="cdi-btn" :disabled="busy" @click="resetForm">{{ t.reset }}</button><button class="cdi-btn primary" :disabled="busy" @click="save">{{ t.apply }}</button></div>',
    '</div>',

    '</div></div>',
    '</v-app-window></v-app-instance>'
  ].join('\n');

  var COLORS = ['#057feb', '#e8930c', '#12a594', '#8e4ec6', '#d6409f', '#5b6b7c', '#6f9a00', '#c2410c'];

  var Instance = {
    template: TEMPLATE,
    data: function () {
      var lang = dsmLang();
      return {
        lang: lang, t: T[lang], icons: ICONS, views: ['overview', 'health', 'temperature', 'selftests', 'settings'],
        view: 'overview', tab: 'Alerts', tabs: ['Alerts', 'Schedule', 'Monitoring', 'About'],
        loaded: false, authError: false, busy: false, menu: false, toast: null, rawHex: true,
        legacyTask: false,
        state: null, settings: null, form: null, serviceRunning: false, version: '', engine: '', now: 0,
        selId: null, names: null, namesEn: null, days: 1, history: {}, sparkPts: [],
        ranges: [{ d: 1, k: 'd1' }, { d: 7, k: 'd7' }, { d: 30, k: 'd30' }, { d: 365, k: 'd365' }]
      };
    },
    computed: {
      drives: function () { return (this.state && this.state.drives) || []; },
      demo: function () { return !!(this.state && this.state.demo); },
      sel: function () {
        var id = this.selId, d = this.drives;
        for (var i = 0; i < d.length; i++) if (d[i].dev === id) return d[i];
        return d[0] || null;
      },
      counts: function () {
        var c = { good: 0, caution: 0, bad: 0, unknown: 0 };
        this.drives.forEach(function (d) { c[c[d.status] === undefined ? 'unknown' : d.status]++; });
        return c;
      },
      attention: function () { return this.drives.filter(function (d) { return d.status === 'caution' || d.status === 'bad'; }); },
      worst: function () { return this.counts.bad ? 'bad' : this.counts.caution ? 'caution' : this.drives.length ? 'good' : 'unknown'; },
      bannerTitle: function () { return !this.drives.length ? this.t.noDrives : this.attention.length ? this.t.attention : this.t.allGood; },
      temps: function () {
        var list = this.drives.filter(function (d) { return typeof d.temperature === 'number' && !d.asleep; });
        if (!list.length) return { avg: null, max: null, where: '' };
        var sum = 0, hot = list[0];
        list.forEach(function (d) { sum += d.temperature; if (d.temperature > hot.temperature) hot = d; });
        return { avg: Math.round(sum / list.length), max: hot.temperature, where: hot.location };
      },
      scanText: function () { return this.state && this.state.scannedAt ? this.when(this.state.scannedAt) : this.t.never; },
      scanTime: function () { return this.state && this.state.scannedAt ? this.clock(this.state.scannedAt) : '—'; },
      interval: function () { return (this.settings && this.settings.monitoring.intervalMinutes) || 10; },
      info: function () {
        var d = this.sel, t = this.t, n = this.num;
        if (!d || !d.model) return [];
        var rows = [[t.firmware, d.firmware], [t.serial, this.serial(d)], [t.iface, d.interface], [t.transfer, d.transferMode], [t.standard, d.standard],
          [t.features, (d.features || []).join(', ')]];
        if (d.isSsd || d.isNvme) {
          rows.push([t.hostReads, d.hostReadsGB === null ? '—' : n(d.hostReadsGB) + ' GB'], [t.hostWrites, d.hostWritesGB === null ? '—' : n(d.hostWritesGB) + ' GB']);
          rows.push([t.life, d.life === null ? '—' : d.life + ' %']);
        } else {
          rows.push([t.rotation, typeof d.rotation === 'number' ? d.rotation + ' RPM' : '—'], [t.buffer, d.bufferKB ? Math.round(d.bufferKB / 1024) + ' MB' : '—']);
        }
        rows.push([t.powerCount, d.powerOnCount === null ? '—' : n(d.powerOnCount) + ' ' + t.count], [t.powerHours, d.powerOnHours === null ? '—' : n(d.powerOnHours) + ' ' + t.hoursLong]);
        rows.push([t.lastShort, this.lastOf(d, 'short')], [t.lastExtended, this.lastOf(d, 'extended')]);
        return rows;
      },
      spark: function () {
        var pts = this.sparkPts, d = this.sel, out = { path: '', min: 0, max: 0, alarmY: null };
        if (!d || pts.length < 2) return out;
        var lo = Infinity, hi = -Infinity;
        pts.forEach(function (p) { lo = Math.min(lo, p[1]); hi = Math.max(hi, p[1]); });
        out.min = lo; out.max = hi;
        var top = Math.max(hi + 2, d.alarmTemperature + 2), bot = Math.min(lo - 2, top - 10);
        var t0 = pts[0][0], t1 = pts[pts.length - 1][0] || t0 + 1;
        var y = function (v) { return 66 - (v - bot) / (top - bot) * 62; };
        out.path = pts.map(function (p, i) { return (i ? 'L' : 'M') + ((p[0] - t0) / Math.max(1, t1 - t0) * 300).toFixed(1) + ' ' + y(p[1]).toFixed(1); }).join(' ');
        out.alarmY = y(d.alarmTemperature);
        return out;
      },
      chart: function () {
        var self = this, series = [], rows = [], lo = Infinity, hi = -Infinity, t0 = Infinity, t1 = -Infinity;
        this.drives.forEach(function (d, i) {
          var pts = self.history[d.id] || [];
          pts.forEach(function (p) { lo = Math.min(lo, p[1]); hi = Math.max(hi, p[1]); t0 = Math.min(t0, p[0]); t1 = Math.max(t1, p[0]); });
        });
        if (lo === Infinity) { lo = 20; hi = 50; }
        lo = Math.floor((lo - 3) / 5) * 5; hi = Math.ceil((hi + 3) / 5) * 5;
        var y = function (v) { return 300 - (v - lo) / (hi - lo) * 280; };
        this.drives.forEach(function (d, i) {
          var pts = self.history[d.id] || [], color = COLORS[i % COLORS.length], mn = null, mx = null;
          pts.forEach(function (p) { mn = mn === null ? p[1] : Math.min(mn, p[1]); mx = mx === null ? p[1] : Math.max(mx, p[1]); });
          if (pts.length > 1) series.push({ dev: d.dev, color: color, path: pts.map(function (p, k) { return (k ? 'L' : 'M') + (40 + (p[0] - t0) / Math.max(1, t1 - t0) * 960).toFixed(1) + ' ' + y(p[1]).toFixed(1); }).join(' ') });
          rows.push({ dev: d.dev, color: color, location: d.location, model: d.model || d.dev, cur: d.asleep ? self.t.asleep : self.tempText(d), min: mn === null ? '—' : mn + ' °C', max: mx === null ? '—' : mx + ' °C', alarm: d.alarmTemperature || '—' });
        });
        var grid = [];
        for (var v = lo; v <= hi; v += 5) grid.push({ v: v, y: y(v) });
        return { series: series, rows: rows, grid: grid, from: t0 === Infinity ? '' : this.when(t0), to: t1 === -Infinity ? '' : this.when(t1) };
      },
      testLog: function () {
        var self = this, rows = [];
        this.drives.forEach(function (d) {
          ((d.selfTest && d.selfTest.log) || []).forEach(function (r) {
            rows.push({ location: d.location, type: r.type, result: r.result, poh: self.num(r.powerOnHours), sort: (d.powerOnHours || 0) - r.powerOnHours,
              cls: r.result === 'passed' ? 'good' : r.result === 'running' ? 'unknown' : (r.result === 'failed' || r.result === 'fatal') ? 'bad' : 'caution', ago: self.agoHours(d, r) });
          });
        });
        rows.sort(function (a, b) { return a.sort - b.sort; });
        return rows.slice(0, 40);
      },
      eventRows: function () {
        var self = this, ev = ((this.state && this.state.events) || []).slice().reverse();
        return ev.slice(0, 50).map(function (e) {
          var a = (e.args || []).map(function (x) { return self.t[x] || x; });
          var tpl = self.t['ev' + e.code] || ('#' + e.code);
          return { when: self.when(e.t), location: e.location, level: e.level, text: fmt(tpl, a[0], a[1], a[2]) };
        });
      },
      intervals: function () {
        var t = this.t;
        return [1, 5, 10, 30, 60, 180, 360, 720, 1440].map(function (m) { return { v: m, l: m < 60 ? fmt(t.minutes, m) : m === 60 ? t.hour1 : fmt(t.hoursN, m / 60) }; });
      },
      keeps: function () {
        var t = this.t;
        return [30, 90, 180, 365, 730, 1825].map(function (d) { return { v: d, l: d < 730 ? fmt(t.daysN, d) : fmt(t.yearsN, d / 365) }; });
      }
    },
    watch: {
      view: function (v) { this.menu = false; if (v === 'temperature') this.loadHistory(); if (v === 'health') this.loadSpark(); },
      selId: function () { if (this.view === 'health') this.loadSpark(); }
    },
    mounted: function () {
      var self = this;
      this.load();
      this.loadNames();
      this.timer = setInterval(function () { self.load(); }, 15000);
      this.onResize = function () { self.fit(); };
      window.addEventListener('resize', this.onResize);
      this.$nextTick(function () {
        self.fit();
        setTimeout(self.onResize, 300); setTimeout(self.onResize, 1500);   // after DSM's opening animation
        if (window.ResizeObserver && self.fitAnchor) { self.resizeObs = new ResizeObserver(self.onResize); self.resizeObs.observe(self.fitAnchor); }
      });
    },
    beforeDestroy: function () {
      clearInterval(this.timer);
      window.removeEventListener('resize', this.onResize);
      if (this.resizeObs) this.resizeObs.disconnect();
    },
    errorCaptured: function (err, vm, info) { noteError('vue: ' + (err && err.stack || err) + ' (' + info + ')'); },
    methods: {
      fmtT: function (k, a, b, c) { return fmt(this.t[k], a, b, c); },
      num: function (v) { return v === null || v === undefined ? '—' : Number(v).toLocaleString(this.lang === 'fre' ? 'fr-FR' : 'en-US'); },
      dash: function (v) { return v === null || v === undefined ? '---' : v; },
      go: function (v) { this.view = v; },
      open: function (d) { this.selId = d.dev; this.view = 'health'; },
      clock: function (ts) { var d = new Date(ts * 1000); return ('0' + d.getHours()).slice(-2) + ':' + ('0' + d.getMinutes()).slice(-2); },
      when: function (ts) {
        var d = new Date(ts * 1000), n = new Date();
        var day = d.toDateString() === n.toDateString() ? this.t.today : d.toLocaleDateString(this.lang === 'fre' ? 'fr-FR' : 'en-GB', { day: 'numeric', month: 'short' });
        return day + ' ' + this.clock(ts);
      },
      duration: function (min) {
        if (!min) return '?';
        return min < 90 ? min + ' min' : (Math.round(min / 6) / 10) + ' h';
      },
      pill: function (d) {
        var s = this.t[d.status] || this.t.unknown;
        return (d.isSsd || d.isNvme) && typeof d.life === 'number' ? s + ' ' + d.life + '%' : s;
      },
      tempText: function (d) { return typeof d.temperature === 'number' ? d.temperature + ' °C' : '—'; },
      shortModel: function (d) { return d.model ? (d.isNvme ? 'NVMe SSD' : d.isSsd ? 'SSD' : d.model.split(/[ -]/).slice(0, 2).join(' ')) : d.dev; },
      ifaceText: function (d) { return d.isNvme ? 'NVMe ' + String(d.transferMode || '').split(' | ')[0] : d.transferMode ? String(d.transferMode).split(' | ')[0].replace('SATA/600', 'SATA 6.0 Gb/s').replace('SATA/300', 'SATA 3.0 Gb/s').replace('SATA/150', 'SATA 1.5 Gb/s') : (d.bus || '—'); },
      usage: function (d) {
        if ((d.isSsd || d.isNvme) && typeof d.hostWritesGB === 'number') return (d.hostWritesGB >= 1000 ? (d.hostWritesGB / 1000).toFixed(1) + ' TB ' : d.hostWritesGB + ' GB ') + this.t.written;
        return typeof d.powerOnHours === 'number' ? this.num(d.powerOnHours) + ' ' + this.t.hours : '—';
      },
      serial: function (d) {
        var s = d.serial || '';
        if (!this.settings || !this.settings.display.hideSerial || s.length <= 4) return s;
        return new Array(s.length - 3).join('•') + s.slice(-4);
      },
      canTest: function (d) { return !!(d.selfTest && d.selfTest.supported && !d.asleep && this.serviceRunning); },
      agoHours: function (d, r) {
        if (typeof d.powerOnHours !== 'number' || typeof r.powerOnHours !== 'number') return '';
        var poh = d.powerOnHours, at = r.powerOnHours;
        if (!d.isNvme && poh > 65535) at += Math.floor(poh / 65536) * 65536;   // ATA log stores 16 bits
        if (at > poh) at -= 65536;
        var days = Math.floor(Math.max(0, poh - at) / 24);
        return days ? fmt(this.t.daysAgo, days) : this.t.today;
      },
      lastOf: function (d, type) {
        var log = (d.selfTest && d.selfTest.log) || [];
        for (var i = 0; i < log.length; i++) if (log[i].type === type) return (this.t[log[i].result] || log[i].result) + ' · ' + this.agoHours(d, log[i]);
        return '—';
      },
      lastTest: function (d) {
        var log = (d.selfTest && d.selfTest.log) || [];
        if (d.selfTest && d.selfTest.running) return fmt(this.t.testRunning, d.selfTest.progress || 0);
        if (!log.length) return '—';
        return (this.t[log[0].type] || log[0].type) + ' · ' + (this.t[log[0].result] || log[0].result) + ' · ' + this.agoHours(d, log[0]);
      },
      attrName: function (d, id) {
        var key = d.smartKey || 'Smart';
        var pick = function (tbl) { return tbl && tbl[key] && tbl[key][id]; };
        return pick(this.names) || pick(this.namesEn) || (this.names && this.names.Smart && this.names.Smart.VENDOR_SPECIFIC) || this.t.vendorSpecific;
      },
      reason: function (d) {
        var t = this.t, self = this;
        if (d.asleep) return t.reasonAsleep;
        if (d.status === 'unknown') return d.error || t.reasonUnknown;
        var tr = d.triggers || [];
        if (tr.length) {
          return tr.map(function (x) {
            if (d.isNvme) return t.reasonNvme;
            if (x.cautionAt !== undefined && x.status === 'caution') return fmt(t.reasonAttr, x.id + ' ' + self.attrName(d, x.id), x.rawNum, x.cautionAt);
            if (x.status === 'bad' && x.thr) return fmt(t.reasonBad, x.id + ' ' + self.attrName(d, x.id), x.cur, x.thr);
            return typeof d.life === 'number' ? fmt(t.reasonLife, d.life) : x.id + ' ' + self.attrName(d, x.id);
          }).filter(function (v, i, a) { return a.indexOf(v) === i; }).join(' · ');
        }
        if (d.status !== 'good' && typeof d.life === 'number') return fmt(t.reasonLife, d.life);
        return d.status === 'good' ? ((d.isSsd || d.isNvme) && typeof d.life === 'number' ? fmt(t.reasonLife, d.life) : '') : '';
      },
      say: function (text, kind) {
        var self = this;
        this.toast = { text: text, kind: kind || 'ok' };
        clearTimeout(this.toastTimer);
        this.toastTimer = setTimeout(function () { self.toast = null; }, 5000);
      },
      load: function () {
        var self = this;
        return api('GET', 'm=state').then(function (j) {
          if (!j.ok) { self.authError = j.httpStatus === 401 || j.httpStatus === 403; if (!self.loaded && !self.authError) self.loaded = true; return; }
          self.authError = false;
          self.state = j.state; self.settings = j.settings; self.serviceRunning = j.serviceRunning; self.legacyTask = !!j.legacyTask; self.version = j.version; self.engine = j.engine; self.now = j.now;
          if (!self.form) self.form = JSON.parse(JSON.stringify(j.settings));
          var first = !self.loaded;
          self.loaded = true;
          if (first || self.view === 'health') self.loadSpark();
          if (self.view === 'temperature') self.loadHistory();
        });
      },
      loadNames: function () {
        var self = this;
        var get = function (code) { return fetch(BASE + 'lang/' + code + '.json', { credentials: 'same-origin' }).then(function (r) { return r.json(); }).catch(function () { return null; }); };
        get('enu').then(function (j) { self.namesEn = j; if (self.lang === 'enu') self.names = j; });
        if (this.lang !== 'enu') get(this.lang).then(function (j) { self.names = j; });
      },
      loadSpark: function () {
        var self = this, d = this.sel;
        if (!d || !d.id) { this.sparkPts = []; return; }
        api('GET', 'm=history&series=temp&days=1&id=' + encodeURIComponent(d.id)).then(function (j) { if (self.sel && self.sel.id === d.id) self.sparkPts = j.ok ? j.points : []; });
      },
      setDays: function (n) { this.days = n; this.loadHistory(); },
      loadHistory: function () {
        var self = this, days = this.days;
        this.drives.forEach(function (d) {
          if (!d.id) return;
          api('GET', 'm=history&series=temp&days=' + days + '&id=' + encodeURIComponent(d.id)).then(function (j) { if (j.ok && self.days === days) self.$set(self.history, d.id, j.points); });
        });
      },
      // The content fills the window below DSM's title bar (which must stay reachable).
      fit: function () {
        var el = this.$refs.root;
        if (!el || !el.parentElement) return;
        el.style.height = '0px';
        var anc = el.parentElement;
        while (anc && anc !== document.body && anc.clientHeight < 200) anc = anc.parentElement;
        if (!anc || anc === document.body) { el.style.height = ''; return; }
        this.fitAnchor = anc;
        var h = Math.floor(anc.getBoundingClientRect().bottom - el.getBoundingClientRect().top - (parseFloat(getComputedStyle(anc).borderBottomWidth) || 0));
        el.style.height = (h > 200 ? h : 560) + 'px';
      },
      // One text file with everything needed to debug: log of the NAS side, state, browser.
      diagnostic: function () {
        var self = this;
        Promise.all([api('GET', 'm=log'), api('GET', 'm=state')]).then(function (r) {
          var mask = function (k, v) { return k === 'serial' && typeof v === 'string' ? '***' + v.slice(-4) : (k === 'id' || k === 'smartKey') && typeof v === 'string' ? v.replace(/[A-Za-z0-9-]{4,}$/, function (x) { return '***' + x.slice(-4); }) : v; };
          var el = self.$refs.root, chain = [];
          for (var n = el; n && n !== document.body && chain.length < 12; n = n.parentElement) chain.push(n.tagName.toLowerCase() + '.' + String(n.className).replace(/\s+/g, '.') + ' ' + n.clientWidth + 'x' + n.clientHeight);
          var text = ['CrystalDiskInfo for DSM diagnostic', new Date().toISOString(), 'package ' + self.version + ', engine ' + self.engine,
            'browser: ' + navigator.userAgent, 'vue: ' + (window.Vue && window.Vue.version), 'language: ' + dsmLang(),
            'api: ' + JSON.stringify({ user: r[0].apiUser, serviceRunning: r[0].serviceRunning, logError: r[0].ok ? undefined : r[0].error, stateError: r[1].ok ? undefined : r[1].error }),
            '', '== window elements (inner to outer)', chain.join('\n'),
            '', '== errors seen by the application', clientErrors.join('\n') || '(none)',
            '', '== log', r[0].log || '(empty)',
            '', '== state', JSON.stringify(r[1], mask, 1)].join('\n');
          var a = document.createElement('a');
          a.href = URL.createObjectURL(new Blob([text], { type: 'text/plain' }));
          a.download = 'crystaldiskinfo-diagnostic.txt';
          document.body.appendChild(a); a.click();
          setTimeout(function () { URL.revokeObjectURL(a.href); a.remove(); }, 1000);
        });
      },
      // The administrator has dealt with the boot-up task left by version 0.1.0.
      dismissLegacy: function () {
        var self = this;
        this.legacyTask = false;
        api('POST', 'm=legacytask', {}).then(function () { self.load(); });
      },
      refresh: function () {
        var self = this;
        this.busy = true;
        api('POST', 'm=refresh', {}).then(function (j) {
          self.busy = false;
          if (!j.ok) self.say(fmt(self.t.refreshFailed, j.error || ''), 'err');
          return self.load();
        });
      },
      test: function (d, kind) {
        var self = this;
        this.menu = false;
        if (kind === 'extended' && !window.confirm(fmt(this.t.confirmExtended, d.location, this.duration(d.selfTest.extendedMinutes)))) return;
        this.busy = true;
        api('POST', 'm=selftest', { id: d.id, kind: kind }).then(function (j) {
          self.busy = false;
          self.say(j.ok ? (kind === 'abort' ? self.t.ev802 : self.t.testStarted) : fmt(self.t.testFailed, j.error || ''), j.ok ? 'ok' : 'err');
          return self.load();
        });
      },
      testAll: function () {
        var self = this;
        if (!window.confirm(this.t.confirmAll)) return;
        this.busy = true;
        api('POST', 'm=selftest', { id: 'all', kind: 'short' }).then(function (j) {
          self.busy = false;
          self.say(j.ok ? self.t.testStarted : fmt(self.t.testFailed, j.error || ''), j.ok ? 'ok' : 'err');
          return self.load();
        });
      },
      healthDefaults: function () { this.form.healthStatus = { t05: 1, tC5: 1, tC6: 1, tFF: 10 }; },
      resetForm: function () { this.form = JSON.parse(JSON.stringify(this.settings)); },
      save: function () {
        var self = this;
        this.busy = true;
        api('POST', 'm=settings', this.form).then(function (j) {
          self.busy = false;
          if (!j.ok) { self.say(self.t.saveFailed, 'err'); return; }
          self.settings = j.settings; self.form = JSON.parse(JSON.stringify(j.settings));
          self.say(self.t.saved, 'ok');
          return self.load();
        });
      },
      exportReport: function () {
        var d = this.sel, self = this, L = [];
        if (!d) return;
        L.push('CrystalDiskInfo for DSM ' + this.version + ' (engine: CrystalDiskInfo ' + this.engine + ')', '');
        L.push(d.location + ' : ' + d.model + ' ' + (d.sizeExact || ''), '  ' + this.t.healthStatus + ' : ' + this.pill(d) + (this.reason(d) ? ' (' + this.reason(d) + ')' : ''), '  ' + this.t.temp + ' : ' + this.tempText(d));
        this.info.forEach(function (r) { L.push('  ' + r[0] + ' : ' + (r[0] === self.t.serial ? d.serial : r[1])); });
        L.push('', '-- S.M.A.R.T. --', 'ID Cur Wor Thr RawValues    Attribute Name');
        (d.attributes || []).forEach(function (a) {
          var p = function (v) { return ('   ' + self.dash(v)).slice(-3); };
          L.push(a.id + ' ' + p(a.cur) + ' ' + p(a.wor) + ' ' + p(a.thr) + ' ' + a.raw + ' ' + self.attrName(d, a.id));
        });
        var blob = new Blob([L.join('\r\n') + '\r\n'], { type: 'text/plain;charset=utf-8' });
        var a = document.createElement('a');
        a.href = URL.createObjectURL(blob);
        a.download = 'CrystalDiskInfo_' + d.location.replace(/[^A-Za-z0-9]+/g, '_') + '.txt';
        document.body.appendChild(a); a.click(); document.body.removeChild(a);
        setTimeout(function () { URL.revokeObjectURL(a.href); }, 1000);
      }
    }
  };

  if (window.SYNO && typeof SYNO.namespace === 'function') SYNO.namespace(APP);
  var ns = window.SYNO.SDS.App.CrystalDiskInfo = window.SYNO.SDS.App.CrystalDiskInfo || {};
  ns.Instance = window.Vue.extend(Instance);
})();
