-- Only an owner grants or revokes the owner role, and the last owner keeps it. Here, because only here is the role
-- known that a write ends up with: sync_user_role, which runs first, also changes it through is_admin.
-- A request of somebody else than an owner sets foxy.keep_owner_role for its update.
CREATE FUNCTION protect_owner_role() RETURNS TRIGGER AS
$$
BEGIN
    IF current_setting('foxy.keep_owner_role', true) = 'on' THEN
        RAISE EXCEPTION 'owner_only';
    END IF;
    IF OLD.role = 'owner' THEN
        -- Owners stepping down at the same time must not count each other.
        PERFORM pg_advisory_xact_lock(hashtext('protect_owner_role'));
        IF NOT EXISTS (SELECT 1 FROM "user" WHERE role = 'owner' AND id <> OLD.id) THEN
            RAISE EXCEPTION 'last_owner';
        END IF;
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

-- Triggers run in the order of their names: this one after sync_user_role.
CREATE TRIGGER user_owner_role
    BEFORE UPDATE
    ON "user"
    FOR EACH ROW
    WHEN ((OLD.role = 'owner') <> (NEW.role = 'owner'))
EXECUTE PROCEDURE protect_owner_role();
