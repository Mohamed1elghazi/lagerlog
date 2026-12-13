-- Non-destructive migration for existing Produktionslager databases.
-- Stop the application before applying. This adds nullable columns and
-- replaces only the four application procedures listed below; it does not
-- delete or rewrite article, transaction, or employee rows.

CREATE TABLE IF NOT EXISTS app_schema_migrations (
    migration_id VARCHAR(100) NOT NULL PRIMARY KEY,
    applied_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB;

SELECT IF(
    EXISTS(
        SELECT 1 FROM information_schema.COLUMNS
        WHERE TABLE_SCHEMA = DATABASE()
          AND TABLE_NAME = 'artikel'
          AND COLUMN_NAME = 'masse'
    ),
    'SELECT 1',
    'ALTER TABLE artikel ADD COLUMN masse DECIMAL(10,3) NULL'
) INTO @migration_sql;
PREPARE migration_stmt FROM @migration_sql;
EXECUTE migration_stmt;
DEALLOCATE PREPARE migration_stmt;

SELECT IF(
    EXISTS(
        SELECT 1 FROM information_schema.COLUMNS
        WHERE TABLE_SCHEMA = DATABASE()
          AND TABLE_NAME = 'artikel'
          AND COLUMN_NAME = 'regal_nr'
    ),
    'SELECT 1',
    'ALTER TABLE artikel ADD COLUMN regal_nr VARCHAR(20) NULL'
) INTO @migration_sql;
PREPARE migration_stmt FROM @migration_sql;
EXECUTE migration_stmt;
DEALLOCATE PREPARE migration_stmt;

DROP PROCEDURE IF EXISTS zubuchen;
DROP PROCEDURE IF EXISTS ekArtErst;
DROP PROCEDURE IF EXISTS teilErst;
DROP PROCEDURE IF EXISTS verkPrAendern;

DELIMITER //

CREATE PROCEDURE zubuchen(IN p_artnr INT, IN p_anz INT, IN p_persnr INT)
BEGIN
    IF p_anz <= 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Anzahl muss groesser als 0 sein';
    END IF;
    UPDATE artikel SET bestand = bestand + p_anz WHERE artikel_id = p_artnr;
    IF ROW_COUNT() = 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Artikel unbekannt';
    END IF;
    INSERT INTO transaktionen (typ, artikel_id, personal_nr, menge)
    VALUES ('Zubuchung', p_artnr, p_persnr, p_anz);
END //

CREATE PROCEDURE ekArtErst(
    IN p_nr INT,
    IN p_bez VARCHAR(150),
    IN p_masse DECIMAL(10,3),
    IN p_preis DECIMAL(10,2),
    IN p_regal VARCHAR(20)
)
BEGIN
    INSERT INTO artikel (
        artikel_id, artikelnummer, bezeichnung, kategorie, bestand,
        mindestbestand, preis, masse, regal_nr
    )
    VALUES (
        p_nr, CONCAT('ART-', LPAD(p_nr, 5, '0')), p_bez,
        'Einkaufsartikel', 0, 25, p_preis, p_masse, p_regal
    );
END //

CREATE PROCEDURE teilErst(
    IN p_nr INT,
    IN p_bez VARCHAR(150),
    IN p_regal VARCHAR(20)
)
BEGIN
    INSERT INTO artikel (
        artikel_id, artikelnummer, bezeichnung, kategorie, bestand,
        mindestbestand, preis, regal_nr
    )
    VALUES (
        p_nr, CONCAT('ART-', LPAD(p_nr, 5, '0')), p_bez,
        'Teil', 0, 25, 0, p_regal
    );
END //

CREATE PROCEDURE verkPrAendern(IN p_bgnr INT, IN p_preis DECIMAL(10,2))
BEGIN
    IF NOT EXISTS (SELECT 1 FROM baugruppen WHERE baugruppe_id = p_bgnr) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = 'Baugruppe unbekannt';
    END IF;
    UPDATE baugruppen SET verkaufspreis = p_preis WHERE baugruppe_id = p_bgnr;
END //

DELIMITER ;

INSERT INTO app_schema_migrations (migration_id)
VALUES ('001_article_fields_and_procedures')
ON DUPLICATE KEY UPDATE applied_at = CURRENT_TIMESTAMP;
