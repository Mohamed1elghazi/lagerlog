CREATE DATABASE IF NOT EXISTS produktionslager CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;
USE produktionslager;

SET FOREIGN_KEY_CHECKS = 0;
SET SESSION cte_max_recursion_depth = 5000;

DROP TABLE IF EXISTS transaktionen;
DROP TABLE IF EXISTS artikel;
DROP TABLE IF EXISTS rohstoffe;
DROP TABLE IF EXISTS baugruppen;
DROP TABLE IF EXISTS lieferanten;
DROP TABLE IF EXISTS speditionen;
DROP TABLE IF EXISTS mitarbeiter;

-- 1. TABELLEN ANLEGEN
CREATE TABLE mitarbeiter (
    PersonalNr INT PRIMARY KEY,
    Vorname VARCHAR(60) NOT NULL,
    Nachname VARCHAR(60) NOT NULL,
    Name VARCHAR(120) NOT NULL,
    Email VARCHAR(120),
    Abteilung VARCHAR(60),
    Passwort VARCHAR(255) NOT NULL,
    Typ VARCHAR(50) NOT NULL
);

CREATE TABLE lieferanten (
    lieferant_id INT PRIMARY KEY,
    name VARCHAR(120) NOT NULL,
    strasse VARCHAR(120),
    plz VARCHAR(10),
    stadt VARCHAR(80),
    telefon VARCHAR(40),
    email VARCHAR(120)
);

CREATE TABLE speditionen (
    spedition_id INT PRIMARY KEY,
    name VARCHAR(120) NOT NULL,
    stadt VARCHAR(80),
    telefon VARCHAR(40)
);

CREATE TABLE artikel (
    artikel_id INT PRIMARY KEY,
    artikelnummer VARCHAR(30) UNIQUE,
    bezeichnung VARCHAR(150) NOT NULL,
    kategorie VARCHAR(60),
    bestand INT NOT NULL,
    mindestbestand INT NOT NULL,
    preis DECIMAL(10,2) NOT NULL,
    lieferant_id INT,
    masse DECIMAL(10,3) NULL,
    regal_nr VARCHAR(20) NULL,
    FOREIGN KEY (lieferant_id) REFERENCES lieferanten(lieferant_id)
);

CREATE TABLE rohstoffe (
    rohstoff_id INT PRIMARY KEY,
    bezeichnung VARCHAR(150) NOT NULL,
    einheit VARCHAR(20),
    bestand INT NOT NULL,
    preis_pro_einheit DECIMAL(10,2),
    lieferant_id INT
);

CREATE TABLE baugruppen (
    baugruppe_id INT PRIMARY KEY,
    bezeichnung VARCHAR(150) NOT NULL,
    bestand INT NOT NULL,
    verkaufspreis DECIMAL(10,2)
);

CREATE TABLE transaktionen (
    transaktion_id INT AUTO_INCREMENT PRIMARY KEY,
    typ VARCHAR(50) NOT NULL,
    artikel_id INT,
    personal_nr INT,
    menge INT NOT NULL,
    betrag DECIMAL(10,2),
    spedition_id INT,
    lieferant_id INT,
    datum DATETIME DEFAULT CURRENT_TIMESTAMP
);

-- 2. MITARBEITER FÜLLEN (1 bis 1000, Passwort für alle = 12345)
INSERT INTO mitarbeiter (PersonalNr, Vorname, Nachname, Name, Email, Abteilung, Passwort, Typ)
WITH RECURSIVE seq AS (
    SELECT 1 AS n UNION ALL SELECT n + 1 FROM seq WHERE n < 1000
)
SELECT
    n,
    ELT(1 + (n % 37),
        'Lukas', 'Hannah', 'Leon', 'Emma', 'Jonas', 'Mia', 'Felix', 'Sophia', 'Paul', 'Lina',
        'Maximilian', 'Emilia', 'Julian', 'Marie', 'Tim', 'Lena', 'Niklas', 'Anna', 'David', 'Laura',
        'Tobias', 'Julia', 'Jan', 'Sarah', 'Philipp', 'Katharina', 'Markus', 'Lisa', 'Stefan', 'Nina',
        'Christian', 'Sabine', 'Thomas', 'Petra', 'Michael', 'Claudia', 'Andreas'),
    ELT(1 + (n % 29),
        'Becker', 'Wagner', 'Schaefer', 'Koch', 'Bauer', 'Richter', 'Klein', 'Wolf', 'Neumann', 'Schwarz',
        'Zimmermann', 'Braun', 'Krueger', 'Hofmann', 'Hartmann', 'Lange', 'Schmitt', 'Werner', 'Schmitz', 'Krause',
        'Meier', 'Lehmann', 'Schulze', 'Maier', 'Koehler', 'Herrmann', 'Koenig', 'Walter', 'Mayer'),
    CONCAT(
        ELT(1 + (n % 37),
            'Lukas', 'Hannah', 'Leon', 'Emma', 'Jonas', 'Mia', 'Felix', 'Sophia', 'Paul', 'Lina',
            'Maximilian', 'Emilia', 'Julian', 'Marie', 'Tim', 'Lena', 'Niklas', 'Anna', 'David', 'Laura',
            'Tobias', 'Julia', 'Jan', 'Sarah', 'Philipp', 'Katharina', 'Markus', 'Lisa', 'Stefan', 'Nina',
            'Christian', 'Sabine', 'Thomas', 'Petra', 'Michael', 'Claudia', 'Andreas'),
        ' ',
        ELT(1 + (n % 29),
            'Becker', 'Wagner', 'Schäfer', 'Koch', 'Bauer', 'Richter', 'Klein', 'Wolf', 'Neumann', 'Schwarz',
            'Zimmermann', 'Braun', 'Krüger', 'Hofmann', 'Hartmann', 'Lange', 'Schmitt', 'Werner', 'Schmitz', 'Krause',
            'Meier', 'Lehmann', 'Schulze', 'Maier', 'Köhler', 'Herrmann', 'König', 'Walter', 'Mayer')
    ),
    LOWER(CONCAT('m.', n, '@produktionslager-steinfurt.de')),
    CASE WHEN n % 3 = 1 THEN 'IT & Verwaltung' WHEN n % 3 = 2 THEN 'Logistik & Lager' ELSE 'Einkauf & Vertrieb' END,
    '827ccb0eea8a706c4c34a16891f84e7b', -- MD5 of demo password 12345 (migrated to salted SHA-256 on first login)
    CASE WHEN n % 3 = 1 THEN 'admin' WHEN n % 3 = 2 THEN 'Lagermitarbeiter' ELSE 'Kaufleute' END
FROM seq;

-- 3. LIEFERANTEN FÜLLEN (1 bis 1000: Deutsche Industrieunternehmen)
INSERT INTO lieferanten (lieferant_id, name, strasse, plz, stadt, telefon, email)
WITH RECURSIVE seq AS (
    SELECT 1 AS n UNION ALL SELECT n + 1 FROM seq WHERE n < 1000
)
SELECT
    n,
    CONCAT(
        ELT(1 + (n % 37),
            'Adolf Würth GmbH & Co. KG', 'Bosch Rexroth AG', 'Festo SE & Co. KG', 'Siemens Industry GmbH',
            'Schaeffler Technologies AG', 'Phoenix Contact GmbH', 'igus GmbH', 'SICK AG',
            'Pilz GmbH & Co. KG', 'SEW-EURODRIVE GmbH', 'WAGO GmbH & Co. KG', 'Rittal GmbH & Co. KG',
            'Harting Deutschland GmbH', 'Balluff GmbH', 'ifm electronic gmbh', 'Pepperl+Fuchs SE',
            'Murrelektronik GmbH', 'Lapp Kabel GmbH', 'Weidmüller Interface GmbH', 'Beckhoff Automation GmbH',
            'KUKA Deutschland GmbH', 'Jungheinrich AG', 'Trumpf Werkzeugmaschinen', 'DMG MORI Deutschland',
            'Hoffmann Supply Chain GmbH', 'Hahn+Kolb Werkzeuge GmbH', 'Reyher Nchfg. GmbH', 'Keller & Kalmbach GmbH',
            'Böllhoff Verbindungstechnik', 'Norma Germany GmbH', 'KTR Systems GmbH', 'Wittenstein SE',
            'Lenze SE', 'Nord Drivesystems GmbH', 'ebm-papst Mulfingen GmbH', 'Ferdinand Gross GmbH', 'Lederer GmbH'),
        ' - ',
        ELT(1 + (n % 29),
            'Zentrale', 'Werk Nord', 'Werk Süd', 'Industrieservice', 'Logistikzentrum',
            'Vertrieb West', 'Sonderbau', 'Ersatzteilservice', 'Großhandel', 'Niederlassung NRW',
            'Technik-Center', 'Systemlösungen', 'B2B-Direkt', 'Komponentenwerk', 'Automatisierung',
            'Antriebstechnik', 'Verbindungstechnik', 'Elektro-Großhandel', 'Stahl & Metall', 'Hydraulik-Service',
            'Pneumatik-Center', 'Sensorik-Sparte', 'Werkzeug-Service', 'Zulieferbetrieb', 'Regionaldepot',
            'Export & Logistik', 'Montagewerk', 'Präzisionstechnik', 'Kundendienst')
    ),
    CONCAT(ELT(1 + (n % 12), 'Industriestraße ', 'Siemensstraße ', 'Boschweg ', 'Werkstraße ', 'Am Bahndamm ', 'Gewerbering ', 'Hafenweg ', 'Daimlerstraße ', 'Zeppelinstraße ', 'Technikpark ', 'Max-Planck-Straße ', 'Dieselstraße '), (n % 140) + 1),
    LPAD(40000 + ((n * 19) % 59000), 5, '0'),
    ELT(1 + ((n * 7) % 31),
        'Burgsteinfurt', 'Münster', 'Rheine', 'Dortmund', 'Essen', 'Köln', 'Düsseldorf', 'Bielefeld',
        'Osnabrück', 'Bochum', 'Stuttgart', 'München', 'Hamburg', 'Berlin', 'Frankfurt am Main',
        'Hannover', 'Nürnberg', 'Karlsruhe', 'Mannheim', 'Aachen', 'Bremen', 'Dresden', 'Leipzig',
        'Augsburg', 'Ulm', 'Freiburg', 'Kassel', 'Wuppertal', 'Mönchengladbach', 'Paderborn', 'Künzelsau'),
    CONCAT('+49 2551 ', 100000 + n),
    CONCAT('vertrieb-', n, '@industrie-zulieferer.de')
FROM seq;

-- 4. SPEDITIONEN FÜLLEN (1 bis 1000)
INSERT INTO speditionen (spedition_id, name, stadt, telefon)
WITH RECURSIVE seq AS (
    SELECT 1 AS n UNION ALL SELECT n + 1 FROM seq WHERE n < 1000
)
SELECT
    n,
    CONCAT(
        ELT(1 + (n % 15), 'DB Schenker', 'Kühne + Nagel', 'Dachser SE', 'DHL Freight', 'Rhenus Logistics',
            'Fiege Logistik', 'Hellmann Worldwide', 'Gebrüder Weiss', 'Emons Spedition', 'Nagel-Group',
            'Hartmann International', 'Zufall Logistics', 'Noerpel Logistik', 'Kraftverkehr Nagel', 'Schmitz Cargobull Logistik'),
        ' Hub #', n
    ),
    ELT(1 + (n % 15), 'Greven', 'Münster', 'Osnabrück', 'Dortmund', 'Unna', 'Hamm', 'Bremen', 'Hamburg', 'Kassel', 'Köln', 'Duisburg', 'Hannover', 'Bielefeld', 'Rheine', 'Emsdetten'),
    CONCAT('+49 2571 ', 200000 + n)
FROM seq;

-- 5. ARTIKEL / NORMTEILE FÜLLEN (1 bis 1000)
INSERT INTO artikel (artikel_id, artikelnummer, bezeichnung, kategorie, bestand, mindestbestand, preis, lieferant_id)
WITH RECURSIVE seq AS (
    SELECT 1 AS n UNION ALL SELECT n + 1 FROM seq WHERE n < 1000
)
SELECT
    n,
    CONCAT('ART-', LPAD(n, 5, '0')),
    CONCAT(
        ELT(1 + (n % 37),
            'Rillenkugellager', 'Zylinderkopfschraube', 'Sechskantmutter', 'Pneumatikzylinder',
            'Induktiver Näherungsschalter', 'Aluminium-Konstruktionsprofil', 'Zahnriemen HTD', 'Leistungsschütz 3-polig',
            'Reihenklemme Durchgang', 'Frequenzumrichter', 'Synchron-Servomotor', 'Hydraulikschlauch',
            'Kugelhahn Messing', 'Wellendichtring', 'O-Ring NBR', 'Linearführung Schiene',
            'Führungswagen Standard', 'Reflexions-Lichtschranke', 'Not-Aus-Schlagtaster', 'SPS-Eingangsmodul',
            'Hutschienen-Netzteil', 'Steuerleitung geschirmt', 'M12-Sensorleitung', 'Industrie-Steckverbinder',
            'Kabelverschraubung', 'Magnetventil 5/2-Wege', 'Druckregelventil', 'Glycerin-Manometer',
            'Elastomer-Wellenkupplung', 'Passfeder Stahl', 'Sicherungsring Welle', 'Unterlegscheibe',
            'Gewindestift Innensechskant', 'Gasdruckfeder', 'Schaltschrank-Filterlüfter', 'Inkremental-Drehgeber',
            'Temperatursensor PT100'),
        ' ',
        ELT(1 + (n % 29),
            '6204-2Z (20x47x14mm)', 'M8x40 DIN 912 A2', 'M10 DIN 934 verzinkt', 'DSNU-25-100-PPV-A',
            'PNP NO M12 4mm', '40x40L Nut 8 (2000mm)', '5M-750 Breite 15mm', '24V DC 4kW 9A',
            '2,5mm² grau Push-In', '0,75kW 3-phasig 400V', '1,5kW 3000 U/min', 'DN12 2SN 1500mm',
            'G 1/2 Zoll PN40', '30x52x7mm BA', '22x3mm 70 Shore', 'HGR20R (1000mm)',
            'HGH20CA Baugröße 20', 'Reichweite 5m 24V', 'Pilzform 40mm Drehentriegelung', '24V DC 8DI/4DO',
            '24V DC 5A 120W', '4x0,75mm² (100m Ring)', '4-polig gerade 5m', 'Han 10E Buchseneinsatz',
            'M20x1,5 IP68 Messing', '24V DC G1/4', '0,5-10 bar G1/4', '0-16 bar Ø63mm',
            'Rotex 24 98 Sh-A')
    ),
    ELT(1 + (n % 6), 'Mechanik', 'Normteile', 'Pneumatik', 'Elektrotechnik', 'Antriebstechnik', 'Sensorik'),
    (n * 17) % 380 + 10,
    25,
    ROUND(1.80 + ((n * 23) % 320) * 1.45, 2),
    ((n * 13) % 1000) + 1
FROM seq;

-- 6. ROHSTOFFE FÜLLEN (1 bis 1000)
INSERT INTO rohstoffe (rohstoff_id, bezeichnung, einheit, bestand, preis_pro_einheit, lieferant_id)
WITH RECURSIVE seq AS (
    SELECT 1 AS n UNION ALL SELECT n + 1 FROM seq WHERE n < 1000
)
SELECT
    n,
    CONCAT(
        ELT(1 + (n % 12), 'Edelstahlrundstab V2A', 'Aluminiumblech AlMg3', 'Baustahl S235JR Flach', 'Kupferdraht blank',
            'Messingsechskant CuZn39Pb3', 'POM-C Rundmaterial schwarz', 'PA6 Guss-Polyamid Platte', 'Automatenstahl 11SMn30',
            'Federstahldraht EN 10270', 'Titanblech Grade 2', 'Grauguss GG25 Rohling', 'Silikon-Granulat SH60'),
        ' Charge #', n
    ),
    ELT(1 + (n % 3), 'kg', 'Meter', 'Tafel'),
    (n * 19) % 900 + 50,
    ROUND(4.20 + (n % 85) * 1.10, 2),
    ((n * 11) % 1000) + 1
FROM seq;

-- 7. BAUGRUPPEN FÜLLEN (1 bis 1000)
INSERT INTO baugruppen (baugruppe_id, bezeichnung, bestand, verkaufspreis)
WITH RECURSIVE seq AS (
    SELECT 1 AS n UNION ALL SELECT n + 1 FROM seq WHERE n < 1000
)
SELECT
    n,
    CONCAT(
        ELT(1 + (n % 10), 'Linearachse komplett', 'Schaltschrank-Steuereinheit', 'Pneumatik-Ventilinsel', 'Servogetriebe-Baugruppe',
            'Förderband-Antriebsmodul', 'Hydraulik-Aggregat kompakt', 'Sensor-Verteilerbox 8-fach', 'Greifermodul 2-Backen',
            'Not-Aus-Sicherheitsrelais-Gruppe', 'Kühlmittel-Pumpeneinheit'),
        ' Typ BG-', LPAD(n, 4, '0')
    ),
    (n * 7) % 120 + 5,
    ROUND(180.00 + (n % 450) * 4.50, 2)
FROM seq;

-- 8. TRANSAKTIONEN FÜLLEN (1 bis 1000)
INSERT INTO transaktionen (typ, artikel_id, personal_nr, menge, betrag, spedition_id, lieferant_id, datum)
WITH RECURSIVE seq AS (
    SELECT 1 AS n UNION ALL SELECT n + 1 FROM seq WHERE n < 1000
)
SELECT
    ELT(1 + (n % 4), 'Wareneingang Normteil', 'Teilabbuchung Produktion', 'Rohstoffabbuchung', 'Baugruppenverkauf'),
    ((n * 3) % 1000) + 1,
    ((n * 7) % 1000) + 1,
    (n % 35) + 1,
    ROUND(((n % 35) + 1) * 18.50, 2),
    ((n * 5) % 1000) + 1,
    ((n * 13) % 1000) + 1,
    DATE_SUB(NOW(), INTERVAL (n * 3) HOUR)
FROM seq;

-- 9. STORED PROCEDURES FÜR DEINE C++ BUTTONS ANLEGEN
DROP PROCEDURE IF EXISTS teilabbuchen;
DROP PROCEDURE IF EXISTS rohstoffabbuchen;
DROP PROCEDURE IF EXISTS NTbestellen;
DROP PROCEDURE IF EXISTS RSbestellen;
DROP PROCEDURE IF EXISTS Baugruppeverkaufen;
DROP PROCEDURE IF EXISTS zubuchen;
DROP PROCEDURE IF EXISTS ekArtErst;
DROP PROCEDURE IF EXISTS teilErst;
DROP PROCEDURE IF EXISTS verkPrAendern;

DELIMITER //

CREATE PROCEDURE teilabbuchen(IN p_teilnr INT, IN p_anz INT, IN p_bgnr INT, IN p_persnr INT)
BEGIN
    UPDATE artikel SET bestand = bestand - p_anz WHERE artikel_id = p_teilnr AND bestand >= p_anz;
    IF ROW_COUNT() = 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Bestand nicht ausreichend oder Artikel unbekannt';
    END IF;
    INSERT INTO transaktionen (typ, artikel_id, personal_nr, menge) VALUES ('Teilabbuchung', p_teilnr, p_persnr, p_anz);
END //

CREATE PROCEDURE rohstoffabbuchen(IN p_rohnr INT, IN p_anz INT, IN p_teilnr INT, IN p_persnr INT)
BEGIN
    UPDATE rohstoffe SET bestand = bestand - p_anz WHERE rohstoff_id = p_rohnr AND bestand >= p_anz;
    IF ROW_COUNT() = 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Rohstoffbestand nicht ausreichend';
    END IF;
    INSERT INTO transaktionen (typ, artikel_id, personal_nr, menge) VALUES ('Rohstoffabbuchung', p_rohnr, p_persnr, p_anz);
END //

CREATE PROCEDURE NTbestellen(IN p_persnr INT, IN p_artnr INT, IN p_anz INT, IN p_betrag DECIMAL(10,2), IN p_spednr INT, IN p_liefnr INT)
BEGIN
    UPDATE artikel SET bestand = bestand + p_anz WHERE artikel_id = p_artnr;
    INSERT INTO transaktionen (typ, artikel_id, personal_nr, menge, betrag, spedition_id, lieferant_id)
    VALUES ('Normteilbestellung', p_artnr, p_persnr, p_anz, p_betrag, p_spednr, p_liefnr);
END //

CREATE PROCEDURE RSbestellen(IN p_persnr INT, IN p_rohnr INT, IN p_anz INT, IN p_betrag DECIMAL(10,2), IN p_spednr INT, IN p_liefnr INT)
BEGIN
    UPDATE rohstoffe SET bestand = bestand + p_anz WHERE rohstoff_id = p_rohnr;
    INSERT INTO transaktionen (typ, artikel_id, personal_nr, menge, betrag, spedition_id, lieferant_id)
    VALUES ('Rohstoffbestellung', p_rohnr, p_persnr, p_anz, p_betrag, p_spednr, p_liefnr);
END //

CREATE PROCEDURE Baugruppeverkaufen(IN p_persnr INT, IN p_bgnr INT, IN p_anz INT, IN p_spednr INT)
BEGIN
    UPDATE baugruppen SET bestand = bestand - p_anz WHERE baugruppe_id = p_bgnr AND bestand >= p_anz;
    IF ROW_COUNT() = 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Baugruppenbestand nicht ausreichend';
    END IF;
    INSERT INTO transaktionen (typ, artikel_id, personal_nr, menge, spedition_id)
    VALUES ('Baugruppenverkauf', p_bgnr, p_persnr, p_anz, p_spednr);
END //

CREATE PROCEDURE zubuchen(IN p_artnr INT, IN p_anz INT, IN p_persnr INT)
BEGIN
    IF p_anz <= 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Anzahl muss groesser als 0 sein';
    END IF;
    UPDATE artikel SET bestand = bestand + p_anz WHERE artikel_id = p_artnr;
    IF ROW_COUNT() = 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Artikel unbekannt';
    END IF;
    INSERT INTO transaktionen (typ, artikel_id, personal_nr, menge) VALUES ('Zubuchung', p_artnr, p_persnr, p_anz);
END //

CREATE PROCEDURE ekArtErst(IN p_nr INT, IN p_bez VARCHAR(150), IN p_masse DECIMAL(10,3), IN p_preis DECIMAL(10,2), IN p_regal VARCHAR(20))
BEGIN
    INSERT INTO artikel (artikel_id, artikelnummer, bezeichnung, kategorie, bestand, mindestbestand, preis, masse, regal_nr)
    VALUES (p_nr, CONCAT('ART-', LPAD(p_nr, 5, '0')), p_bez, 'Einkaufsartikel', 0, 25, p_preis, p_masse, p_regal);
END //

CREATE PROCEDURE teilErst(IN p_nr INT, IN p_bez VARCHAR(150), IN p_regal VARCHAR(20))
BEGIN
    INSERT INTO artikel (artikel_id, artikelnummer, bezeichnung, kategorie, bestand, mindestbestand, preis, regal_nr)
    VALUES (p_nr, CONCAT('ART-', LPAD(p_nr, 5, '0')), p_bez, 'Teil', 0, 25, 0, p_regal);
END //

CREATE PROCEDURE verkPrAendern(IN p_bgnr INT, IN p_preis DECIMAL(10,2))
BEGIN
    IF NOT EXISTS (SELECT 1 FROM baugruppen WHERE baugruppe_id = p_bgnr) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Baugruppe unbekannt';
    END IF;
    UPDATE baugruppen SET verkaufspreis = p_preis WHERE baugruppe_id = p_bgnr;
END //

DELIMITER ;
SET FOREIGN_KEY_CHECKS = 1;
