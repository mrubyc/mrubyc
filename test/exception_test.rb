
class ExceptionTest < Picotest::Test

  description "raise"
  def test_exception_rescued
    v = nil
    begin
      raise
    rescue
      v = :ok_rescue
    end
    assert_equal(:ok_rescue, v)
  end

  def test_exception_rescued_with_message
    v = nil
    begin
      raise "RAISE"
    rescue => e
      v = e.message
    end
    assert_equal("RAISE", v)
  end

  def test_exception_rescued_with_class
    v = nil
    begin
      raise StandardError
    rescue => e
      v = e.message
    end
    assert_equal("StandardError", v)
  end

  class MyError < StandardError
  end

  description "to_s of an exception class is the class name"
  def test_exception_class_to_s
    assert_equal("Exception", Exception.to_s)
    assert_equal("RuntimeError", RuntimeError.to_s)
    assert_equal("ExceptionTest::MyError", MyError.to_s)
    v = nil
    begin
      raise "RAISE"
    rescue => e
      v = "#{e.class}: #{e}"
    end
    assert_equal("RuntimeError: RAISE", v)
  end

  def test_exception_ensure
    v = nil
    begin
      raise
    rescue
    ensure
      v = :ok_ensure
    end
    assert_equal(:ok_ensure, v)
  end


  def test_exception_ensure
    bad = true
    begin
      begin
        raise
      ensure
        bad = false
      end
    rescue
    end
    assert(!bad)
  end

  description "assert_raise can simply identify an exception class"
  def test_name_error
    assert_raise(NameError) do
      NoExistClass.new
    end
  end

  class AbstractShape
    def area
      raise AbstractMethodError, "area must be implemented"
    end
  end

  class Square < AbstractShape
    def area
      4
    end
  end

  description "AbstractMethodError is raised from an abstract method"
  def test_abstract_method_error
    assert_equal(4, Square.new.area)
    assert_raise(AbstractMethodError) do
      AbstractShape.new.area
    end
    v = nil
    begin
      AbstractShape.new.area
    rescue AbstractMethodError => e
      v = "#{e.class}: #{e.message}"
    end
    assert_equal("AbstractMethodError: area must be implemented", v)
  end

  description "AbstractMethodError is not a StandardError"
  def test_abstract_method_error_hierarchy
    e = AbstractMethodError.new
    assert(e.is_a?(Exception))
    assert(!e.is_a?(StandardError))
    assert(!e.is_a?(NotImplementedError))
  end

  description "a bare rescue does not catch AbstractMethodError"
  def test_abstract_method_error_bare_rescue
    v = nil
    begin
      begin
        raise AbstractMethodError
      rescue
        v = :standard
      end
    rescue Exception
      v = :exception
    end
    assert_equal(:exception, v)
  end

  description "assert_raise also accepts an instance of an exception class to check its message"
  def test_argument_error_new
    assert_raise(ArgumentError, "wrong number of arguments") do
      String.new("1", "2")
    end
  end

  description "assert_raise accepts multiple parameters and asserts true in 'OR condition'"
  def test_asserts_among_multiple_exceptions
    assert_raise(NameError, ArgumentError, "wrong number of arguments") do
      String.new("1", "2")
    end
  end

end
