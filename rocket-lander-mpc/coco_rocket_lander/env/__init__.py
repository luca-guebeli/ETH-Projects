from .env_cfg import UserArgs


def __getattr__(name):
    if name == "SystemModel":
        from .system_model import SystemModel

        return SystemModel
    raise AttributeError(name)
