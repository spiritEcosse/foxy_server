ALTER TABLE "user"
    ADD COLUMN role          TEXT    NOT NULL DEFAULT 'customer'
        CHECK (role IN ('owner', 'admin', 'editor', 'customer')),
    ADD COLUMN status        TEXT    NOT NULL DEFAULT 'active' CHECK (status IN ('active', 'invited', 'suspended')),
    ADD COLUMN notes         TEXT    NOT NULL DEFAULT '',
    ADD COLUMN notify_orders BOOLEAN NOT NULL DEFAULT true,
    ADD COLUMN notify_drops  BOOLEAN NOT NULL DEFAULT true;

UPDATE "user" SET role = 'admin' WHERE is_admin;

-- is_admin is what gives access; the role and the flag must not disagree, whichever of them a write sets.
CREATE FUNCTION sync_user_role() RETURNS TRIGGER AS
$$
BEGIN
    IF TG_OP = 'INSERT' THEN
        IF NEW.is_admin AND NEW.role = 'customer' THEN
            NEW.role = 'admin';
        END IF;
    ELSIF NEW.role = OLD.role AND NEW.is_admin <> OLD.is_admin THEN
        NEW.role = CASE WHEN NEW.is_admin THEN 'admin' ELSE 'customer' END;
    END IF;
    NEW.is_admin = NEW.role IN ('owner', 'admin');
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER sync_user_role
    BEFORE INSERT OR UPDATE
    ON "user"
    FOR EACH ROW
EXECUTE PROCEDURE sync_user_role();

-- Removes what an account holds. Orders are records that have to stay, so an account with orders is made
-- anonymous instead, keeping the name and the addresses they were shipped to.
CREATE FUNCTION delete_account(account INT) RETURNS VOID AS
$$
BEGIN
    IF EXISTS (SELECT 1 FROM "user" WHERE id = account AND role = 'owner') THEN
        RAISE EXCEPTION 'owner_protected';
    END IF;

    DELETE FROM basket WHERE user_id = account AND NOT EXISTS (SELECT 1 FROM "order" WHERE basket_id = basket.id);
    DELETE FROM review WHERE user_id = account;
    DELETE FROM address WHERE user_id = account AND NOT EXISTS (SELECT 1 FROM "order" WHERE address_id = address.id);

    IF EXISTS (SELECT 1 FROM "order" WHERE user_id = account) THEN
        UPDATE "user"
        SET email          = 'deleted-' || account || '@deleted.invalid',
            password       = '',
            birthday       = NULL,
            has_newsletter = false,
            notify_orders  = false,
            notify_drops   = false,
            notes          = '',
            role           = 'customer',
            status         = 'suspended'
        WHERE id = account;
    ELSE
        DELETE FROM "user" WHERE id = account;
    END IF;
END;
$$ LANGUAGE plpgsql;
