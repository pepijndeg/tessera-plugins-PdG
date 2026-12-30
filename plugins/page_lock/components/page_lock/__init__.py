import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import smart_display
from esphome.const import CONF_ID

CODEOWNERS = ["@pepijndegroot"]
DEPENDENCIES = ["smart_display"]

page_lock_ns = cg.esphome_ns.namespace("page_lock")
PageLock = page_lock_ns.class_("PageLock", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(PageLock),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await smart_display.register_plugin(var, __file__)
