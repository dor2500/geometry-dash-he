<div dir="rtl">

<p align="center"><a href="../../releases/latest"><img src="docs/banner.jpg" width="900"></a></p>

# Geometry Dash בעברית

מוד מעריצים לגרסת Windows של **Geometry Dash 2.2**: תרגום לעברית, מצב 8bit, בחירת FPS, רינדור ב-4K, קריין בעברית, חמישה שלבים חדשים – ו**שלב השבוע**, שנבנה לבד מכל שיר שתבחרו.

**[⬇️ הורדה וצפייה בטריילר](../../releases/latest)**

> המוד לא כולל את המשחק. צריך עותק משלכם של [Geometry Dash](https://store.steampowered.com/app/322170/Geometry_Dash/).

## מה יש

| | |
|---|---|
| 🇮🇱 **עברית** | תפריטים, הגדרות, הישגים, הודעות והכיתובים המצוירים על הכפתורים, עם טקסט מימין לשמאל |
| 👾 **מצב 8bit** | פיקסלים, 4 פלטות (NES, ‏Game Boy, ‏Commodore 64, צבעי המשחק), גודל פיקסל לבחירה, וגם צליל 8bit |
| ⏱️ **FPS לבחירה** | מ-1 עד 120, עם מונה על המסך |
| 🖥️ **4K** | המשחק מצויר ב-2160 שורות גם כשהחלון קטן יותר |
| 🎙️ **קריין בעברית** | מגיב לפסילות, לשיאים ולאחוזים, ולפעמים סתם מפטפט. אפשר לכבות |
| 🎵 **5 שלבים חדשים** | מקל עד דמון, כל אחד עם מוזיקת צ'יפטיון מקורית |
| 📅 **שלב השבוע** | בוחרים שיר ורמת קושי, והמוד מוצא את הקצב ובונה שלב שהמכשולים בו יושבים על הפעימות |

<p align="center"><img src="docs/menu.jpg" width="440"> <img src="docs/creator.jpg" width="440"><br>
<img src="docs/garage.jpg" width="440"> <img src="docs/complete.jpg" width="440"></p>

## מצב 8bit

<p align="center"><img src="docs/8bit.gif" width="560"></p>
<p align="center"><img src="docs/8bit-nes.jpg" width="290"> <img src="docs/8bit-gb.jpg" width="290"> <img src="docs/8bit-c64.jpg" width="290"></p>

## שלב השבוע

1. בתפריט הראשי לוחצים למעלה על **"שלב השבוע!"** (אחרי שבניתם שלב לשבוע הזה כתוב שם "שלבים").
2. בוחרים שיר (MP3, ‏OGG, ‏WAV או FLAC), או גוררים קובץ לתוך המשחק.
3. בוחרים רמה: קל, רגיל, קשה, קשה מאוד, מטורף או דמון.
4. **"בניית שלב השבוע"** – ותוך רגע אתם בפנים.

לכל שבוע יש שלב אחד, ובנייה חדשה מחליפה אותו. השבועות הקודמים נשארים ברשימה, וכל השלבים נשמרים גם ב"השלבים שלי", שם אפשר לערוך אותם. השיר נשאר אצלכם במחשב.

<p align="center"><img src="docs/weekly.jpg" width="440"> <img src="docs/level-ship.jpg" width="440"><br>
<img src="docs/level-demon.jpg" width="440"> <img src="docs/level-neon.jpg" width="440"></p>

## התקנה

**דרך מומלצת (מתקין אוטומטי):**
1. מורידים את `geometry-dash-he-setup.exe` מדף ה-[Releases](../../releases/latest).
2. מפעילים, מוודאים שנבחרה התיקייה שבה נמצא `GeometryDash.exe` (מאתר אוטומטית את Steam או תיקייה סמוכה), ולוחצים **התקן מוד**.

**התקנה ידנית (ZIP):**
1. מורידים את `geometry-dash-he.zip` מדף ה-[Releases](../../releases/latest).
2. מחלצים את **כל** התוכן לתיקייה שבה נמצא `GeometryDash.exe`.
3. מפעילים את המשחק.

**הסרה:** דרך `geometry-dash-he-setup.exe` ← **הסר מוד**, או סוגרים את המשחק ומפעילים את `gdhe\uninstall.cmd`. המוד רק מוסיף קבצים, ולא משנה אף קובץ של המשחק.

| מקש | פעולה |
|---|---|
| **F10** | חלון ההגדרות והשלבים |
| **F8** | 8bit פועל / כבוי |

<p align="center"><img src="docs/settings.jpg" width="600"></p>

## כדאי לדעת

* נבנה ונבדק רק על **2.200 ל-Windows**. בגרסה אחרת חלק מהתכונות לא יעבדו, וזה לא נבדק.
* לא עובד יחד עם **Geode** – שניהם משתמשים באותו שם קובץ (`XINPUT9_1_0.dll`).
* הקריין משתמש בקול העברי של Windows. אם הוא חסר: הגדרות ← זמן ושפה ← דיבור ← הוספת קולות ← עברית. את המשפטים אפשר לערוך ב-`gdhe\voice.tsv`.
* נשארו באנגלית: שמות השלבים והשירים המקוריים, הסברים ארוכים על טריגרים בעורך, הלוגו ושלט החנות.
* התרגום יושב ב-`gdhe\lang.tsv`. מצאתם טעות? פתחו Issue.

## English

Fan-made Hebrew mod for Geometry Dash 2.200 (Windows): right-to-left translation, 8-bit picture and sound, a 1–120 FPS limit, 4K supersampling, a Hebrew announcer, five new levels with original chiptune music, and a "level of the week" generator that turns a song into a beat-synced level at one of six difficulties. It is a proxy DLL that changes everything in memory; no game files are included or modified. Build with `build.ps1` (Visual Studio C++ tools). Technical notes: [MODLOG.md](MODLOG.md).

## קרדיטים

* **Geometry Dash** שייך ל-[RobTop Games](https://www.robtopgames.com). המוד לא רשמי ולא קשור לחברה.
* גופנים: Fredoka, Rubik וגברת לוין – ברישיון SIL OFL 1.1 (קובצי הרישיון ב-`fonts/`).
* [MinHook](https://github.com/TsudaKageyu/minhook) · כתובות הפונקציות לפי [Geode bindings](https://github.com/geode-sdk/bindings).
* הקוד, התרגום והמוזיקה נכתבו בעזרת בינה מלאכותית (Claude) ונבדקו במשחק עצמו. רישיון הקוד: MIT.

</div>
