'''
ros2 run demo_nodes_py add_two_ints_server
ros2 run python_async_node service
ros2 run python_async_node client
'''
import asyncio

from example_interfaces.srv import AddTwoInts, Trigger
import rclpy
from rclpy.experimental import AsyncNode


class TriggerServer(AsyncNode):

    def __init__(self):
        super().__init__('trigger_server')
        self._client = self.create_client(AddTwoInts, 'add_two_ints')
        self._service = self.create_service(
            Trigger, 'trigger', self._callback
        )

    async def _callback(self, _request, response):
        self.get_logger().info('Waiting for add_two_ints service...')
        await self._client.wait_for_service()

        self.get_logger().info('Calling add_two_ints with a=2, b=2')
        nested_request = AddTwoInts.Request(a=2, b=2)
        nested_response = await self._client.call(nested_request)

        response.success = True
        response.message = f'2+2={nested_response.sum}'
        return response


async def _async_main():
    with rclpy.init():
        node = TriggerServer()
        await node.run()


def main():
    asyncio.run(_async_main())


if __name__ == '__main__':
    main()